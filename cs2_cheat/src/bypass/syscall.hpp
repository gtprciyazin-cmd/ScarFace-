#pragma once
// Direct syscall engine for x64 Windows.
//
// WHY: VAC and many EDR products hook Win32 APIs (ReadProcessMemory,
// WriteProcessMemory, OpenProcess) in user space. By calling the kernel
// directly with the raw syscall instruction we skip those hooks entirely.
//
// HOW: We locate ntdll.dll from the PEB (no LoadLibrary, no imports),
// parse its export table to find NtReadVirtualMemory etc., read the
// system-service number (SSN) from the stub bytes, then execute our
// own stub with that SSN. If the function's first bytes are hooked
// (JMP trampoline) we scan nearby exports to derive the correct SSN.
//
// RESULT: memory reads/writes never touch the hooked API path.

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <winternl.h>
#include <cstdint>
#include <cstring>

#pragma comment(lib, "ntdll.lib")

namespace bypass {
namespace detail {

// x64 syscall stub bytes:
// 4C 8B D1          mov r10, rcx
// B8 xx xx xx xx   mov eax, SSN
// 0F 05             syscall
// C3                ret
static constexpr uint8_t kStubTemplate[] = {
    0x4C, 0x8B, 0xD1,              // mov r10, rcx
    0xB8, 0x00, 0x00, 0x00, 0x00,  // mov eax, 0 (patched with SSN)
    0x0F, 0x05,                     // syscall
    0xC3                            // ret
};
static constexpr size_t kStubSsnOffset = 4; // byte index where SSN sits

// Get ntdll base from the PEB — no LoadLibrary, no imports.
inline uintptr_t get_ntdll_base() {
    // TEB.ProcessEnvironmentBlock -> PEB.Ldr -> InMemoryOrderModuleList
    // second entry is always ntdll.dll on Windows
#ifdef _WIN64
    auto* peb = reinterpret_cast<PEB*>(__readgsqword(0x60));
#else
    auto* peb = reinterpret_cast<PEB*>(__readfsdword(0x30));
#endif
    auto* ldr = peb->Ldr;
    auto* entry = CONTAINING_RECORD(
        ldr->InMemoryOrderModuleList.Flink->Flink, // skip exe, get ntdll
        LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks);
    return reinterpret_cast<uintptr_t>(entry->DllBase);
}

// Parse ntdll export table, return address of function by name hash
// (we avoid string comparisons in the hot path; use a simple hash).
inline uint32_t fnv1a(const char* s) {
    uint32_t h = 0x811c9dc5u;
    while (*s) h = (h ^ static_cast<uint8_t>(*s++)) * 0x01000193u;
    return h;
}

inline uintptr_t get_export(uintptr_t base, uint32_t name_hash) {
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    auto* nt  = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    auto* exp = reinterpret_cast<IMAGE_EXPORT_DIRECTORY*>(base + dir.VirtualAddress);

    auto* names  = reinterpret_cast<uint32_t*>(base + exp->AddressOfNames);
    auto* ords   = reinterpret_cast<uint16_t*>(base + exp->AddressOfNameOrdinals);
    auto* funcs  = reinterpret_cast<uint32_t*>(base + exp->AddressOfFunctions);

    for (uint32_t i = 0; i < exp->NumberOfNames; ++i) {
        const char* name = reinterpret_cast<const char*>(base + names[i]);
        if (fnv1a(name) == name_hash)
            return base + funcs[ords[i]];
    }
    return 0;
}

// Read SSN from an ntdll stub. Returns 0xFFFF on failure.
// Handles: unhooked (B8 xx xx xx xx at offset 4) and
//          hooked (scans forward for syscall 0F 05, then backtracks to mov eax).
inline uint16_t read_ssn(uintptr_t func_addr) {
    auto* bytes = reinterpret_cast<uint8_t*>(func_addr);

    // Unhoooked: mov r10,rcx = 4C 8B D1 at [0]; mov eax,SSN = B8 at [3]
    if (bytes[0] == 0x4C && bytes[1] == 0x8B && bytes[2] == 0xD1 && bytes[3] == 0xB8)
        return *reinterpret_cast<uint16_t*>(func_addr + 4);

    // Hooked: scan up to 32 bytes for `syscall` (0F 05) then step back to mov eax (B8)
    for (int i = 0; i < 32; ++i) {
        if (bytes[i] == 0x0F && bytes[i+1] == 0x05) {
            // Walk backward to find B8 (mov eax)
            for (int j = i - 1; j >= 0; --j) {
                if (bytes[j] == 0xB8)
                    return *reinterpret_cast<uint16_t*>(func_addr + j + 1);
            }
        }
    }
    return 0xFFFF; // could not find SSN
}

// Allocate RWX memory for the stub and patch in the SSN.
// Returns callable function pointer or nullptr on failure.
inline void* build_stub(uint16_t ssn) {
    void* mem = VirtualAlloc(nullptr, sizeof(kStubTemplate),
                             MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!mem) return nullptr;
    std::memcpy(mem, kStubTemplate, sizeof(kStubTemplate));
    // Patch SSN at offset 4 (little-endian uint32, upper 16 bits = 0)
    *reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(mem) + kStubSsnOffset) = ssn;
    return mem;
}

} // namespace detail

// ---- Public API ----

// NtReadVirtualMemory signature
using FnNtReadVirtualMemory = NTSTATUS(NTAPI*)(
    HANDLE   ProcessHandle,
    PVOID    BaseAddress,
    PVOID    Buffer,
    SIZE_T   NumberOfBytesToRead,
    PSIZE_T  NumberOfBytesRead);

using FnNtWriteVirtualMemory = NTSTATUS(NTAPI*)(
    HANDLE   ProcessHandle,
    PVOID    BaseAddress,
    PVOID    Buffer,
    SIZE_T   NumberOfBytesToWrite,
    PSIZE_T  NumberOfBytesWritten);

// CLIENT_ID may not be exposed in all SDK configurations — define locally
struct NtClientId { HANDLE UniqueProcess; HANDLE UniqueThread; };

using FnNtOpenProcess = NTSTATUS(NTAPI*)(
    PHANDLE             ProcessHandle,
    ACCESS_MASK         DesiredAccess,
    POBJECT_ATTRIBUTES  ObjectAttributes,
    NtClientId*         ClientId);

// Singleton holder for resolved stubs.
struct SyscallStubs {
    FnNtReadVirtualMemory  NtReadVirtualMemory{};
    FnNtWriteVirtualMemory NtWriteVirtualMemory{};
    FnNtOpenProcess        NtOpenProcess{};
    bool                   ok{};

    // Lazy-init. Call once at startup.
    bool init() {
        if (ok) return true;
        using namespace detail;

        uintptr_t ntdll = get_ntdll_base();
        if (!ntdll) return false;

        // FNV-1a hashes of the function names (computed at compile-time conceptually,
        // but we just call fnv1a() once at init — not in the hot path).
        auto resolve = [&](const char* name) -> void* {
            uintptr_t addr = get_export(ntdll, fnv1a(name));
            if (!addr) return nullptr;
            uint16_t ssn = read_ssn(addr);
            if (ssn == 0xFFFF) return nullptr;
            return build_stub(ssn);
        };

        NtReadVirtualMemory  = reinterpret_cast<FnNtReadVirtualMemory> (resolve("NtReadVirtualMemory"));
        NtWriteVirtualMemory = reinterpret_cast<FnNtWriteVirtualMemory>(resolve("NtWriteVirtualMemory"));
        NtOpenProcess        = reinterpret_cast<FnNtOpenProcess>       (resolve("NtOpenProcess"));

        ok = NtReadVirtualMemory && NtWriteVirtualMemory && NtOpenProcess;
        return ok;
    }
};

// Global instance
inline SyscallStubs& stubs() {
    static SyscallStubs s;
    return s;
}

} // namespace bypass
