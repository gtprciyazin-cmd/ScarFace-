#include "process.hpp"
#include <Psapi.h>
#pragma comment(lib, "Psapi.lib")

bool Process::attach(const wchar_t* process_name) {
    close();

    // Initialize syscall stubs once (idempotent after first call)
    bypass::stubs().init();

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;

    PROCESSENTRY32W entry{ .dwSize = sizeof(PROCESSENTRY32W) };
    bool found = false;
    if (Process32FirstW(snap, &entry)) {
        do {
            if (wcscmp(entry.szExeFile, process_name) == 0) {
                pid_  = entry.th32ProcessID;
                found = true;
                break;
            }
        } while (Process32NextW(snap, &entry));
    }
    CloseHandle(snap);

    if (!found) return false;

    auto& sc = bypass::stubs();
    if (sc.ok && sc.NtOpenProcess) {
        // Use direct syscall NtOpenProcess — skips API hooks
        OBJECT_ATTRIBUTES oa{};
        oa.Length = sizeof(oa);
        bypass::NtClientId cid{};
        cid.UniqueProcess = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(pid_));
        cid.UniqueThread  = nullptr;
        HANDLE h{};
        NTSTATUS st = sc.NtOpenProcess(&h,
            PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_QUERY_INFORMATION,
            &oa, &cid);
        if (st >= 0 && h) {
            handle_ = h;
            return true;
        }
    }

    // Fallback: standard OpenProcess (syscall stubs unavailable)
    handle_ = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_QUERY_INFORMATION, FALSE, pid_);
    return valid();
}

void Process::close() {
    if (valid()) {
        CloseHandle(handle_);
        handle_ = nullptr;
        pid_    = 0;
    }
}

uintptr_t Process::module_base(const wchar_t* name) const {
    if (!valid()) return 0;

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid_);
    if (snap == INVALID_HANDLE_VALUE) return 0;

    MODULEENTRY32W mod{ .dwSize = sizeof(MODULEENTRY32W) };
    uintptr_t base = 0;
    if (Module32FirstW(snap, &mod)) {
        do {
            if (wcscmp(mod.szModule, name) == 0) {
                base = reinterpret_cast<uintptr_t>(mod.modBaseAddr);
                break;
            }
        } while (Module32NextW(snap, &mod));
    }
    CloseHandle(snap);
    return base;
}

bool Process::validate_module(uintptr_t base, SIZE_T expected_size) const {
    if (!valid() || !base) return false;
    // Check DOS header magic
    uint16_t dos_magic = read<uint16_t>(base);
    if (dos_magic != 0x5A4D) return false; // "MZ"
    // e_lfanew
    int32_t e_lfanew = read<int32_t>(base + 0x3C);
    if (e_lfanew <= 0 || e_lfanew > 0x1000) return false;
    // PE signature
    uint32_t pe_sig = read<uint32_t>(base + e_lfanew);
    if (pe_sig != 0x00004550) return false; // "PE\0\0"
    // SizeOfImage from optional header (offset 0x50 from PE sig for x64)
    uint32_t image_size = read<uint32_t>(base + e_lfanew + 0x50);
    // Allow ±50% of expected size as a sanity bound
    if (expected_size > 0 && (image_size < expected_size / 2 || image_size > expected_size * 2))
        return false;
    return true;
}

std::string Process::read_string(uintptr_t addr, size_t max_len) const {
    if (!valid() || !addr) return {};
    std::string s(max_len, '\0');
    SIZE_T bytes_read{};
    auto& sc = bypass::stubs();
    if (sc.ok) {
        sc.NtReadVirtualMemory(handle_,
            reinterpret_cast<PVOID>(addr), s.data(), max_len, &bytes_read);
    } else {
        ReadProcessMemory(handle_, reinterpret_cast<LPCVOID>(addr), s.data(), max_len, &bytes_read);
    }
    s.resize(strnlen(s.c_str(), bytes_read));
    return s;
}
