#include <windows.h>
#include <shlwapi.h>
#include <string>

static std::wstring GetExeDir() {
    wchar_t buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    PathRemoveFileSpecW(buf);
    return buf;
}

static bool Is64BitWindows() {
#if defined(_WIN64)
    return true;
#else
    BOOL wow64 = FALSE;
    typedef BOOL(WINAPI* LPFN_ISWOW64PROCESS)(HANDLE, PBOOL);
    auto fn = reinterpret_cast<LPFN_ISWOW64PROCESS>(
        GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process"));
    if (fn && fn(GetCurrentProcess(), &wow64) && wow64) return true;
    return false;
#endif
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow) {
    (void)hInst;
    std::wstring dir = GetExeDir();
    std::wstring x64Path = dir + L"\\SchadgeInspector_x64.exe";
    std::wstring x86Path = dir + L"\\SchadgeInspector_x86.exe";

    std::wstring target;
    if (Is64BitWindows()) {
        if (GetFileAttributesW(x64Path.c_str()) != INVALID_FILE_ATTRIBUTES) target = x64Path;
        else if (GetFileAttributesW(x86Path.c_str()) != INVALID_FILE_ATTRIBUTES) target = x86Path;
    } else {
        if (GetFileAttributesW(x86Path.c_str()) != INVALID_FILE_ATTRIBUTES) target = x86Path;
    }

    if (target.empty()) {
        MessageBoxW(nullptr,
            L"Не найден подходящий бинарник (SchadgeInspector_x64.exe / SchadgeInspector_x86.exe).",
            L"SchadgeInspector", MB_ICONERROR);
        return 1;
    }

    STARTUPINFOW si{ sizeof(si) };
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = (WORD)nCmdShow;
    PROCESS_INFORMATION pi{};

    std::wstring cmd = L"\"" + target + L"\"";
    if (!CreateProcessW(target.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &si, &pi)) {
        MessageBoxW(nullptr, L"Не удалось запустить SchadgeInspector.", L"SchadgeInspector", MB_ICONERROR);
        return 1;
    }

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}