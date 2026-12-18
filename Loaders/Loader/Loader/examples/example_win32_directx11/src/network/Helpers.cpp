#include "Helpers.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <tlhelp32.h>
#include <mutex>
#include <chrono>
#include <iomanip>
#include <cstdarg>
#include <cstdio>
#include <filesystem>

namespace fs = std::filesystem;

// ==================== IMPLEMENTATIONS ====================

DWORD FindProcessId(const wchar_t* processName) {
    DWORD pid = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;

    PROCESSENTRY32W entry;
    entry.dwSize = sizeof(entry);

    if (Process32FirstW(snap, &entry)) {
        do {
            if (_wcsicmp(entry.szExeFile, processName) == 0) {
                pid = entry.th32ProcessID;
                break;
            }
        } while (Process32NextW(snap, &entry));
    }

    CloseHandle(snap);
    return pid;
}

bool TerminateProcessesByName(const wchar_t* processName, DWORD waitMs) {
    bool foundAny = false;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return true; // Se não consegue snapshot, assume que o processo não existe

    PROCESSENTRY32W entry;
    entry.dwSize = sizeof(entry);

    if (Process32FirstW(snap, &entry)) {
        do {
            if (_wcsicmp(entry.szExeFile, processName) != 0) {
                continue;
            }

            foundAny = true;
            HANDLE process = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID);
            if (!process) {
                continue;
            }

            if (TerminateProcess(process, 0)) {
                WaitForSingleObject(process, waitMs);
            }

            CloseHandle(process);
        } while (Process32NextW(snap, &entry));
    }

    CloseHandle(snap);
    return true;
}

void CleanupMapsDirectory();
void CleanupMeshesDirectory();
void CleanupMeshes2Directory();

void CleanupCheatAndWatcherBinaries() {
    // 1. Terminate all watcher and cheat processes
    const wchar_t* const kProcessNames[] = {
        L"app.exe",
        L"cs264.exe",
        L"sunsetcs2.exe",
        L"r64.exe",
        L"csgoapp.exe"
    };

    for (const wchar_t* procName : kProcessNames) {
        TerminateProcessesByName(procName, 1500);
    }

    // 2. Identify the loader's own directory and executable name
    wchar_t currentExePath[MAX_PATH] = {};
    GetModuleFileNameW(NULL, currentExePath, MAX_PATH);
    std::wstring fullPathStr = currentExePath;
    size_t lastBackslash = fullPathStr.find_last_of(L"\\/");
    std::wstring loaderDir = (lastBackslash != std::wstring::npos) ? fullPathStr.substr(0, lastBackslash + 1) : L"";
    std::wstring loaderExeName = (lastBackslash != std::wstring::npos) ? fullPathStr.substr(lastBackslash + 1) : fullPathStr;

    // 3. Scan the loader's folder for cheat/watcher files, leaving the loader itself untouched
    if (!loaderDir.empty()) {
        WIN32_FIND_DATAW fd = {};
        HANDLE hFind = FindFirstFileW((loaderDir + L"*.*").c_str(), &fd);
        if (hFind != INVALID_HANDLE_VALUE) {
            do {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                    continue;

                std::wstring fileName = fd.cFileName;
                if (_wcsicmp(fileName.c_str(), loaderExeName.c_str()) == 0)
                    continue;

                bool isTargetBinary = (
                    _wcsicmp(fileName.c_str(), L"app.exe") == 0 ||
                    _wcsicmp(fileName.c_str(), L"cs2-dumper.exe") == 0 ||
                    _wcsicmp(fileName.c_str(), L"cs264.exe") == 0 ||
                    _wcsicmp(fileName.c_str(), L"sunsetcs2.exe") == 0 ||
                    _wcsicmp(fileName.c_str(), L"inferniums2.exe") == 0 ||
                    _wcsicmp(fileName.c_str(), L"r64.exe") == 0 ||
                    _wcsicmp(fileName.c_str(), L"csgoapp.exe") == 0 ||
                    _wcsicmp(fileName.c_str(), L"c2i.dll") == 0 ||
                    _wcsicmp(fileName.c_str(), L"infernium.dll") == 0 ||
                    _wcsicmp(fileName.c_str(), L"game2026log.bin") == 0 ||
                    _wcsicmp(fileName.c_str(), L"roblox2026log.bin") == 0 ||
                    _wcsicmp(fileName.c_str(), L"csgo2026log.bin") == 0 ||
                    _wcsicmp(fileName.c_str(), L"offsets.json") == 0
                );

                if (isTargetBinary) {
                    std::wstring targetFilePath = loaderDir + fileName;
                    SetFileAttributesW(targetFilePath.c_str(), FILE_ATTRIBUTE_NORMAL);
                    for (int retry = 0; retry < 3; ++retry) {
                        if (DeleteFileW(targetFilePath.c_str())) break;
                        Sleep(50);
                    }
                }
            } while (FindNextFileW(hFind, &fd));
            FindClose(hFind);
        }
    }

    // 4. Also scan %TEMP% for known cheat / watcher binaries and logs
    wchar_t tempPath[MAX_PATH] = {};
    DWORD tempLen = GetTempPathW(MAX_PATH, tempPath);
    if (tempLen > 0 && tempLen < MAX_PATH) {
        std::wstring tempDir = tempPath;
        if (!tempDir.empty() && tempDir.back() != L'\\')
            tempDir += L'\\';

        const wchar_t* const kTempBinaries[] = {
            L"app.exe",
            L"cs2-dumper.exe",
            L"cs264.exe",
            L"sunsetcs2.exe",
            L"inferniums2.exe",
            L"r64.exe",
            L"csgoapp.exe",
            L"infernium.dll",
            L"c2i.dll",
            L"game2026log.bin",
            L"roblox2026log.bin",
            L"csgo2026log.bin",
            L"offsets.json"
        };

        for (const wchar_t* binName : kTempBinaries) {
            std::wstring targetPath = tempDir + binName;
            if (GetFileAttributesW(targetPath.c_str()) != INVALID_FILE_ATTRIBUTES) {
                SetFileAttributesW(targetPath.c_str(), FILE_ATTRIBUTE_NORMAL);
                for (int retry = 0; retry < 3; ++retry) {
                    if (DeleteFileW(targetPath.c_str())) break;
                    Sleep(50);
                }
            }
        }
    }

    // 5. Remove the temporary asset directories extracted for the cheat
    CleanupMapsDirectory();
    CleanupMeshesDirectory();
    CleanupMeshes2Directory();
}

void CleanupMapsDirectory()
{
    wchar_t tempPath[MAX_PATH] = {};
    DWORD len = GetTempPathW(MAX_PATH, tempPath);
    if (len == 0 || len >= MAX_PATH) return;

    std::wstring mapsDir = std::wstring(tempPath);
    if (!mapsDir.empty() && mapsDir.back() != L'\\') mapsDir += L'\\';
    mapsDir += L"maps";

    std::error_code ec;
    if (fs::exists(mapsDir, ec)) {
        fs::remove_all(mapsDir, ec);
    }
}

void CleanupMeshesDirectory()
{
    wchar_t tempPath[MAX_PATH] = {};
    DWORD len = GetTempPathW(MAX_PATH, tempPath);
    if (len == 0 || len >= MAX_PATH) return;

    std::wstring meshesDir = std::wstring(tempPath);
    if (!meshesDir.empty() && meshesDir.back() != L'\\') meshesDir += L'\\';
    meshesDir += L"meshes";

    std::error_code ec;
    if (fs::exists(meshesDir, ec)) {
        fs::remove_all(meshesDir, ec);
    }
}

void CleanupMeshes2Directory()
{
    wchar_t tempPath[MAX_PATH] = {};
    DWORD len = GetTempPathW(MAX_PATH, tempPath);
    if (len == 0 || len >= MAX_PATH) return;

    std::wstring meshes2Dir = std::wstring(tempPath);
    if (!meshes2Dir.empty() && meshes2Dir.back() != L'\\') meshes2Dir += L'\\';
    meshes2Dir += L"meshes2";

    std::error_code ec;
    if (fs::exists(meshes2Dir, ec)) {
        fs::remove_all(meshes2Dir, ec);
    }
}

#ifdef NO_PROTECTION
// ==================== DEBUG LOGGING ====================
static std::mutex g_DebugLogMutex;

static std::string GetDebugLogFilePath(bool useTemp)
{
    if (useTemp) {
        char tempPath[MAX_PATH] = {};
        GetTempPathA(MAX_PATH, tempPath);
        return std::string(tempPath) + "sunset_debug.log";
    }
    char exePath[MAX_PATH] = {};
    GetModuleFileNameA(NULL, exePath, MAX_PATH);
    char* lastSlash = strrchr(exePath, '\\');
    if (lastSlash) *(lastSlash + 1) = '\0';
    return std::string(exePath) + "sunset_debug.log";
}

void LogDebug(const std::string& msg)
{
    std::lock_guard<std::mutex> lock(g_DebugLogMutex);

    auto now = std::chrono::system_clock::now();
    auto now_time_t = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;

    std::tm bt;
    localtime_s(&bt, &now_time_t);

    std::ostringstream ss;
    ss << "[" << std::put_time(&bt, "%Y-%m-%d %H:%M:%S")
       << "." << std::setfill('0') << std::setw(3) << ms.count()
       << "] [TID:" << GetCurrentThreadId() << "] "
       << msg << "\n";

    std::string formatted = ss.str();
    OutputDebugStringA(formatted.c_str());

    // Write to exe dir
    std::string path1 = GetDebugLogFilePath(false);
    std::ofstream f1(path1, std::ios::app);
    if (f1.is_open()) {
        f1 << formatted;
        f1.flush();
    }

    // Write to %TEMP%
    std::string path2 = GetDebugLogFilePath(true);
    std::ofstream f2(path2, std::ios::app);
    if (f2.is_open()) {
        f2 << formatted;
        f2.flush();
    }
}

void LogDebugFormat(const char* fmt, ...)
{
    char buffer[2048];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    LogDebug(std::string(buffer));
}

static LONG WINAPI DebugCrashHandler(EXCEPTION_POINTERS* pException)
{
    if (pException && pException->ExceptionRecord) {
        HMODULE hMod = NULL;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            (LPCSTR)pException->ExceptionRecord->ExceptionAddress, &hMod);
        char modName[MAX_PATH] = "Unknown";
        if (hMod) GetModuleFileNameA(hMod, modName, MAX_PATH);
        DWORD64 offset = hMod ? ((DWORD64)pException->ExceptionRecord->ExceptionAddress - (DWORD64)hMod) : 0;

        LogDebugFormat("[CRASH] Unhandled Exception! Code=0x%08X at Address=0x%p (Module: %s + 0x%llX)",
            pException->ExceptionRecord->ExceptionCode,
            pException->ExceptionRecord->ExceptionAddress,
            modName, offset);

        // Try writing minidump
        HMODULE hDbgHelp = LoadLibraryA("dbghelp.dll");
        if (hDbgHelp) {
            typedef BOOL(WINAPI* MiniDumpWriteDump_t)(
                HANDLE, DWORD, HANDLE, DWORD,
                void*, void*, void*);
            MiniDumpWriteDump_t pfnMiniDumpWriteDump = (MiniDumpWriteDump_t)GetProcAddress(hDbgHelp, "MiniDumpWriteDump");
            if (pfnMiniDumpWriteDump) {
                HANDLE hFile = CreateFileA("sunset_crash.dmp", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
                if (hFile != INVALID_HANDLE_VALUE) {
                    struct {
                        DWORD ThreadId;
                        PEXCEPTION_POINTERS ExceptionPointers;
                        BOOL ClientPointers;
                    } mdei;
                    mdei.ThreadId = GetCurrentThreadId();
                    mdei.ExceptionPointers = pException;
                    mdei.ClientPointers = FALSE;
                    pfnMiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), hFile, 0 /* MiniDumpNormal */, &mdei, NULL, NULL);
                    CloseHandle(hFile);
                    LogDebug("[CRASH] Minidump saved to sunset_crash.dmp");
                }
            }
        }
    } else {
        LogDebug("[CRASH] Unhandled Exception occurred (no exception info).");
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

void InitializeCrashHandler()
{
    SetUnhandledExceptionFilter(DebugCrashHandler);
    LogDebug("[CrashHandler] UnhandledExceptionFilter registered.");
}
#endif // NO_PROTECTION

std::string FormatDateDDMMYYYY(const std::string& rawDate)
{
    if (rawDate.empty()) {
        time_t t = time(nullptr);
        tm tmVal = {};
        localtime_s(&tmVal, &t);
        char buf[32];
        sprintf_s(buf, "%02d/%02d/%04d", tmVal.tm_mday, tmVal.tm_mon + 1, tmVal.tm_year + 1900);
        return std::string(buf);
    }

    std::string s = rawDate;
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), [](unsigned char ch) { return !std::isspace(ch); }));
    s.erase(std::find_if(s.rbegin(), s.rend(), [](unsigned char ch) { return !std::isspace(ch); }).base(), s.end());

    if (s.empty() || s == "Active" || s == "Recent" || s == "Today") {
        time_t t = time(nullptr);
        tm tmVal = {};
        localtime_s(&tmVal, &t);
        char buf[32];
        sprintf_s(buf, "%02d/%02d/%04d", tmVal.tm_mday, tmVal.tm_mon + 1, tmVal.tm_year + 1900);
        return std::string(buf);
    }

    if (s.length() == 10 && s[2] == '/' && s[5] == '/') {
        return s;
    }

    int y = 0, m = 0, d = 0;
    if (sscanf_s(s.c_str(), "%d-%d-%d", &y, &m, &d) == 3 ||
        sscanf_s(s.c_str(), "%d/%d/%d", &y, &m, &d) == 3) {
        if (y > 1000 && m >= 1 && m <= 12 && d >= 1 && d <= 31) {
            char buf[32];
            sprintf_s(buf, "%02d/%02d/%04d", d, m, y);
            return std::string(buf);
        }
    }

    if (sscanf_s(s.c_str(), "%d-%d-%d", &d, &m, &y) == 3 ||
        sscanf_s(s.c_str(), "%d.%d.%d", &d, &m, &y) == 3) {
        if (y > 1000 && m >= 1 && m <= 12 && d >= 1 && d <= 31) {
            char buf[32];
            sprintf_s(buf, "%02d/%02d/%04d", d, m, y);
            return std::string(buf);
        }
    }

    bool isNumeric = true;
    for (char c : s) {
        if (!std::isdigit((unsigned char)c)) { isNumeric = false; break; }
    }
    if (isNumeric && s.length() >= 9) {
        try {
            time_t ts = std::stoll(s);
            tm tmVal = {};
            localtime_s(&tmVal, &ts);
            char buf[32];
            sprintf_s(buf, "%02d/%02d/%04d", tmVal.tm_mday, tmVal.tm_mon + 1, tmVal.tm_year + 1900);
            return std::string(buf);
        } catch (...) {}
    }

    // Fallback: return current date formatted as dd/mm/yyyy
    time_t t = time(nullptr);
    tm tmVal = {};
    localtime_s(&tmVal, &t);
    char buf[32];
    sprintf_s(buf, "%02d/%02d/%04d", tmVal.tm_mday, tmVal.tm_mon + 1, tmVal.tm_year + 1900);
    return std::string(buf);
}
