#pragma once

#include <string>
#include <vector>
#include <thread>
#include <utility>
#include <atomic>
#include <Windows.h>

// ImGui headers
#include "imgui.h"
#include "imgui_internal.h"

// ========== UTILITY FUNCTIONS ==========
DWORD FindProcessId(const wchar_t* processName);
bool TerminateProcessesByName(const wchar_t* processName, DWORD waitMs = 3000);
void CleanupCheatAndWatcherBinaries();
void CleanupMapsDirectory();
void CleanupMeshesDirectory();
void CleanupMeshes2Directory();
std::string FormatDateDDMMYYYY(const std::string& rawDate);

// ========== DEBUG LOGGING ==========
#ifdef NO_PROTECTION
void LogDebug(const std::string& msg);
void LogDebugFormat(const char* fmt, ...);
void InitializeCrashHandler();
#else
#define LogDebug(msg) ((void)0)
#define LogDebugFormat(fmt, ...) ((void)0)
#define InitializeCrashHandler() ((void)0)
#endif
