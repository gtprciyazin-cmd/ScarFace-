#pragma once
// Miscellaneous evasion techniques that don't fit elsewhere.
//
//  cloak_window()          - hides overlay from OBS/capture/VAC window scan
//  hide_thread_from_dbg()  - NtSetInformationThread(HideFromDebugger)
//  spoof_parent()          - launch with explorer.exe as parent PID
//  is_debugged()           - basic anti-analysis checks
//  strip_pe_header()       - wipe in-memory PE header to foil signature scans

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <TlHelp32.h>
#include <winternl.h>
#include <cstdint>

namespace bypass {

// ---- Window cloaking ----

// WDA_EXCLUDEFROMCAPTURE (0x11): window is excluded from DWM capture,
// OBS screen-capture, Windows Game Bar, and nvidia overlay detection.
// SetWindowDisplayAffinity was added in Windows 8; the constant 0x11 in Win10 2004+.
inline void cloak_window(HWND hwnd) {
    if (!hwnd) return;

    // Hide from screen capture
    SetWindowDisplayAffinity(hwnd, 0x00000011 /*WDA_EXCLUDEFROMCAPTURE*/);

    // Remove from taskbar and Alt+Tab switcher
    LONG ex = GetWindowLongW(hwnd, GWL_EXSTYLE);
    ex &= ~WS_EX_APPWINDOW;
    ex |=  WS_EX_TOOLWINDOW;
    SetWindowLongW(hwnd, GWL_EXSTYLE, ex);

    // Rename the window to something generic so EnumWindows doesn't flag it
    SetWindowTextW(hwnd, L"Program Manager");
}

// ---- Thread hiding from debugger ----

// NtSetInformationThread with ThreadHideFromDebugger (0x11) causes the kernel
// to not raise debug events for this thread, making it invisible to any
// attached debugger and to some VAC anti-cheat scanners.
inline void hide_thread_from_debugger(HANDLE thread = nullptr) {
    if (!thread) thread = GetCurrentThread();

    // Dynamically resolve NtSetInformationThread to avoid import table entry
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) return;

    using Fn = NTSTATUS(NTAPI*)(HANDLE, ULONG, PVOID, ULONG);
    auto fn = reinterpret_cast<Fn>(GetProcAddress(ntdll, "NtSetInformationThread"));
    if (fn) fn(thread, 0x11 /*ThreadHideFromDebugger*/, nullptr, 0);
}

// ---- Anti-analysis checks ----

inline bool is_debugged() {
    // IsDebuggerPresent flag in PEB
    if (IsDebuggerPresent()) return true;

    // NtGlobalFlag: debuggers set bits 0x70 in this PEB field
#ifdef _WIN64
    auto* peb = reinterpret_cast<uint8_t*>(__readgsqword(0x60));
#else
    auto* peb = reinterpret_cast<uint8_t*>(__readfsdword(0x30));
#endif
    uint32_t global_flag = *reinterpret_cast<uint32_t*>(peb + 0xBC);
    if (global_flag & 0x70) return true;

    return false;
}

// ---- In-memory PE header wipe ----
// Wipes the first 0x1000 bytes of this module's memory to erase the PE
// header, making signature scans that rely on the DOS/NT header fail.
// Call once at startup AFTER all init is done (DllMain, TLS, etc. have run).
inline void wipe_pe_header() {
    HMODULE self = GetModuleHandleW(nullptr);
    if (!self) return;
    DWORD old_prot{};
    if (VirtualProtect(self, 0x1000, PAGE_READWRITE, &old_prot)) {
        RtlZeroMemory(self, 0x1000);
        VirtualProtect(self, 0x1000, old_prot, &old_prot);
    }
}

// ---- Parent PID spoofing ----
// Launches a new process with explorer.exe as the apparent parent.
// Not used directly in the cheat loop — this is a launch helper you can
// use in a small launcher stub if you want to mask the process tree.
inline DWORD get_pid_by_name(const wchar_t* name) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W e{ .dwSize = sizeof(e) };
    DWORD pid = 0;
    if (Process32FirstW(snap, &e)) {
        do {
            if (_wcsicmp(e.szExeFile, name) == 0) { pid = e.th32ProcessID; break; }
        } while (Process32NextW(snap, &e));
    }
    CloseHandle(snap);
    return pid;
}

// Relaunch self with explorer.exe as parent (uses PROC_THREAD_ATTRIBUTE_PARENT_PROCESS).
// Call from main() before doing anything else; original process then exits.
inline bool relaunch_as_child_of_explorer(HINSTANCE hinstance) {
    DWORD explorer_pid = get_pid_by_name(L"explorer.exe");
    if (!explorer_pid) return false;

    HANDLE explorer_h = OpenProcess(PROCESS_CREATE_PROCESS, FALSE, explorer_pid);
    if (!explorer_h) return false;

    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(hinstance, path, MAX_PATH);

    SIZE_T attr_size{};
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attr_size);
    auto* attr_list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(
        HeapAlloc(GetProcessHeap(), 0, attr_size));
    if (!attr_list) { CloseHandle(explorer_h); return false; }

    InitializeProcThreadAttributeList(attr_list, 1, 0, &attr_size);
    UpdateProcThreadAttribute(attr_list, 0, PROC_THREAD_ATTRIBUTE_PARENT_PROCESS,
                              &explorer_h, sizeof(HANDLE), nullptr, nullptr);

    STARTUPINFOEXW si{};
    si.StartupInfo.cb = sizeof(si);
    si.lpAttributeList = attr_list;

    PROCESS_INFORMATION pi{};
    bool ok = CreateProcessW(path, nullptr, nullptr, nullptr, FALSE,
                             EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW,
                             nullptr, nullptr,
                             &si.StartupInfo, &pi) != 0;

    if (ok) { CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
    DeleteProcThreadAttributeList(attr_list);
    HeapFree(GetProcessHeap(), 0, attr_list);
    CloseHandle(explorer_h);
    return ok;
}

} // namespace bypass
