#pragma once
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <TlHelp32.h>
#include <winternl.h>
#include <string>
#include <cstdint>
#include <optional>
#include "bypass/syscall.hpp"

// Wraps a handle to cs2.exe and provides typed RPM/WPM via direct syscalls.
// All reads return a default-constructed T on failure; call valid() before trusting results.
class Process {
public:
    Process() = default;
    ~Process() { close(); }

    Process(const Process&)            = delete;
    Process& operator=(const Process&) = delete;

    // Attach to process by name. Returns true on success.
    // Uses NtOpenProcess via direct syscall stub (bypasses API hooks).
    bool attach(const wchar_t* process_name);

    void close();

    [[nodiscard]] bool valid() const { return handle_ != nullptr && handle_ != INVALID_HANDLE_VALUE; }

    // Module base RVA lookup. Returns 0 if not found.
    [[nodiscard]] uintptr_t module_base(const wchar_t* name) const;

    // Validate that `base` looks like a loaded PE image of roughly expected_size bytes.
    [[nodiscard]] bool validate_module(uintptr_t base, SIZE_T expected_size) const;

    template<typename T>
    [[nodiscard]] T read(uintptr_t addr) const {
        T value{};
        if (!valid() || !addr) return value;
        auto& sc = bypass::stubs();
        if (sc.ok) {
            sc.NtReadVirtualMemory(handle_,
                reinterpret_cast<PVOID>(addr), &value, sizeof(T), nullptr);
        } else {
            ReadProcessMemory(handle_, reinterpret_cast<LPCVOID>(addr), &value, sizeof(T), nullptr);
        }
        return value;
    }

    // Read a null-terminated string (up to max_len chars).
    [[nodiscard]] std::string read_string(uintptr_t addr, size_t max_len = 64) const;

    template<typename T>
    bool write(uintptr_t addr, const T& value) const {
        if (!valid() || !addr) return false;
        auto& sc = bypass::stubs();
        if (sc.ok) {
            SIZE_T written{};
            NTSTATUS st = sc.NtWriteVirtualMemory(handle_,
                reinterpret_cast<PVOID>(addr),
                const_cast<T*>(&value), sizeof(T), &written);
            return st >= 0 && written == sizeof(T);
        }
        SIZE_T written{};
        return WriteProcessMemory(handle_, reinterpret_cast<LPVOID>(addr), &value, sizeof(T), &written)
            && written == sizeof(T);
    }

    [[nodiscard]] DWORD pid() const { return pid_; }

private:
    HANDLE handle_{};
    DWORD  pid_{};
};
