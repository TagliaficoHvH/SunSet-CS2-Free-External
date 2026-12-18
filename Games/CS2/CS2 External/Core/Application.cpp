#include "Application.h"

#include <Windows.h>
#include <dwmapi.h>
#include <TlHelp32.h>

#include <string>
#include <fstream>
#include <exception>

#include "../cs/settings/Settings.h"

#pragma comment(lib, "dwmapi.lib")

// ============================================================================
// WINDOW MANAGEMENT
// ============================================================================

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

LRESULT CALLBACK WindowManager::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp))
        return 0;

    switch (msg) {
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

HWND WindowManager::Create(HINSTANCE instance) {
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.lpszClassName = L"SunSet CS2";
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(101));
    wc.hIconSm = wc.hIcon;

    if (!RegisterClassExW(&wc))
        return nullptr;

    HWND hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW,
        wc.lpszClassName, L"SunSet CS2",
        WS_POPUP,
        0, 0,
        g_Settings.screen.width,
        g_Settings.screen.height,
        nullptr, nullptr, instance, nullptr
    );

    if (!hwnd)
        return nullptr;

    SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 255, LWA_ALPHA);

    RECT clientArea, windowArea;
    GetClientRect(hwnd, &clientArea);
    GetWindowRect(hwnd, &windowArea);

    POINT diff = {};
    ClientToScreen(hwnd, &diff);

    MARGINS margins = {
        windowArea.left + (diff.x - windowArea.left),
        windowArea.top + (diff.y - windowArea.top),
        clientArea.right,
        clientArea.bottom
    };

    DwmExtendFrameIntoClientArea(hwnd, &margins);
    return hwnd;
}

void WindowManager::ToggleTransparency(HWND hwnd, bool transparent) {
    LONG style = GetWindowLong(hwnd, GWL_EXSTYLE);
    style = transparent ? (style | WS_EX_TRANSPARENT) : (style & ~WS_EX_TRANSPARENT);
    SetWindowLong(hwnd, GWL_EXSTYLE, style);
    SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 255, LWA_ALPHA);
}

// ============================================================================
// PROCESS UTILITIES
// ============================================================================

bool IsProcessRunning(const char* processName) {
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE)
        return false;

    PROCESSENTRY32 pe;
    pe.dwSize = sizeof(PROCESSENTRY32);

    if (Process32First(hSnapshot, &pe)) {
        do {
            if (_stricmp(pe.szExeFile, processName) == 0) {
                CloseHandle(hSnapshot);
                return true;
            }
        } while (Process32Next(hSnapshot, &pe));
    }

    CloseHandle(hSnapshot);
    return false;
}

bool VerifyWatcherProcess() {
    // 1. Verify that the Watcher mutex is active and owned
    HANDLE hMutex = OpenMutexA(SYNCHRONIZE, FALSE, "Global\\SunSet_Watcher_Session_Active");
    if (!hMutex) {
        hMutex = OpenMutexA(SYNCHRONIZE, FALSE, "Local\\SunSet_Watcher_Session_Active");
    }
    if (!hMutex) {
        return false;
    }
    CloseHandle(hMutex);

    // 2. Prepare expected Temp path for app.exe
    char expectedTempDir[MAX_PATH] = {};
    DWORD tempLen = GetTempPathA(MAX_PATH, expectedTempDir);
    if (tempLen == 0 || tempLen >= MAX_PATH)
        return false;

    std::string expectedAppPath = expectedTempDir;
    if (!expectedAppPath.empty() && expectedAppPath.back() != '\\') {
        expectedAppPath += '\\';
    }
    expectedAppPath += "app.exe";

    char normalizedExpected[MAX_PATH] = {};
    if (!GetLongPathNameA(expectedAppPath.c_str(), normalizedExpected, MAX_PATH)) {
        strcpy_s(normalizedExpected, expectedAppPath.c_str());
    }

    // 3. Scan process list for app.exe and verify its executable path and binary size
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE)
        return false;

    PROCESSENTRY32 pe = {};
    pe.dwSize = sizeof(PROCESSENTRY32);
    bool verified = false;

    if (Process32First(hSnapshot, &pe)) {
        do {
            if (_stricmp(pe.szExeFile, "app.exe") == 0) {
                HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
                if (hProc) {
                    char fullPath[MAX_PATH] = {};
                    DWORD pathLen = MAX_PATH;
                    if (QueryFullProcessImageNameA(hProc, 0, fullPath, &pathLen)) {
                        char normalizedFull[MAX_PATH] = {};
                        if (!GetLongPathNameA(fullPath, normalizedFull, MAX_PATH)) {
                            strcpy_s(normalizedFull, fullPath);
                        }

                        // Compare normalized paths (case-insensitive)
                        if (_stricmp(normalizedFull, normalizedExpected) == 0) {
                            // Check file size of the binary (genuine packed Watcher is ~7.5 MB, dummy is < 1 MB)
                            WIN32_FILE_ATTRIBUTE_DATA fileAttr = {};
                            if (GetFileAttributesExA(normalizedFull, GetFileExInfoStandard, &fileAttr)) {
                                ULONGLONG fileSize = ((ULONGLONG)fileAttr.nFileSizeHigh << 32) | fileAttr.nFileSizeLow;
                                if (fileSize >= 2 * 1024 * 1024) { // At least 2 MB
                                    verified = true;
                                    CloseHandle(hProc);
                                    break;
                                }
                            }
                        }
                    }
                    CloseHandle(hProc);
                }
            }
        } while (Process32Next(hSnapshot, &pe));
    }

    CloseHandle(hSnapshot);
    return verified;
}

HWND FindCS2Window() {
    return FindWindowW(nullptr, L"Counter-Strike 2");
}

bool WindowBelongsToProcess(HWND hwnd, DWORD processId) {
    if (!hwnd || processId == 0)
        return false;

    DWORD windowPid = 0;
    GetWindowThreadProcessId(hwnd, &windowPid);
    return windowPid == processId;
}

// ============================================================================
// SELF-DESTRUCT
// ============================================================================

void SelfDelete() {
    // Local open-source build: the executable must never delete itself.
}

bool WriteLoaderStartupConfirmation() {
    char tempPath[MAX_PATH] = {};
    DWORD len = GetTempPathA(MAX_PATH, tempPath);
    if (len == 0 || len >= MAX_PATH)
        return false;

    // NOTE: must match the XOR key the loader uses to verify this file.
    const std::string key = "InferniumSecretKeyDesLoadertoCheats_builds_canbechangedalways_221211121115446823115451025498ifloaderthesame";
    const std::string plain = "cs2";
    std::string encrypted(plain.size(), '\0');

    for (size_t i = 0; i < plain.size(); ++i)
        encrypted[i] = plain[i] ^ key[i % key.size()];

    const std::string filePath = std::string(tempPath) + "game2026log.bin";
    std::ofstream out(filePath, std::ios::binary | std::ios::trunc);
    if (!out.is_open())
        return false;

    out.write(encrypted.data(), static_cast<std::streamsize>(encrypted.size()));
    out.close();
    return out.good();
}

// ============================================================================
// CRASH HANDLING
// ============================================================================

void ShowCrashReason(const wchar_t* reason) {
#ifdef _DEBUG
    if (!reason) return;
    FILE* f = nullptr;
    if (_wfopen_s(&f, L"crash_reason.txt", L"a, ccs=UTF-8") == 0 && f) {
        fwprintf(f, L"[%llu] %s\n", (unsigned long long)time(nullptr), reason);
        fclose(f);
    }
    MessageBoxW(nullptr, reason, L"SunSet Crash", MB_OK | MB_ICONERROR);
#else
    // Production / Release: Never create files or display messages
    (void)reason;
    DeleteFileW(L"crash_reason.txt");
#endif
}

static LONG WINAPI CrashExceptionFilter(EXCEPTION_POINTERS* exceptionInfo) {
#ifdef _DEBUG
    wchar_t message[512] = {};
    DWORD code = exceptionInfo && exceptionInfo->ExceptionRecord
        ? exceptionInfo->ExceptionRecord->ExceptionCode
        : 0;
    void* address = exceptionInfo && exceptionInfo->ExceptionRecord
        ? exceptionInfo->ExceptionRecord->ExceptionAddress
        : nullptr;

    swprintf_s(message,
        L"Unhandled exception closed the external.\n\nCode: 0x%08X\nAddress: 0x%p",
        code, address);

    ShowCrashReason(message);
#endif
    ExitProcess(0);
    return EXCEPTION_EXECUTE_HANDLER;
}

void InstallCrashReasonHandlers() {
    SetUnhandledExceptionFilter(CrashExceptionFilter);
    std::set_terminate([]() {
#ifdef _DEBUG
        ShowCrashReason(L"std::terminate closed the external. This usually means an uncaught C++ exception or fatal runtime error.");
#endif
        ExitProcess(0);
    });
}
