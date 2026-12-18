#pragma once

#include <Windows.h>
#include <string>

// ============================================================================
// WINDOW MANAGEMENT
// ============================================================================

class WindowManager {
public:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static HWND Create(HINSTANCE instance);
    static void ToggleTransparency(HWND hwnd, bool transparent);
};

// ============================================================================
// PROCESS UTILITIES
// ============================================================================

/// Checks if a process with the given name is currently running.
bool IsProcessRunning(const char* processName);

/// Verifies that the genuine SunSet Watcher (app.exe) is running from %TEMP% with valid size and active session mutex.
bool VerifyWatcherProcess();

/// Finds the CS2 window handle.
HWND FindCS2Window();

/// Checks if a window belongs to the specified process ID.
bool WindowBelongsToProcess(HWND hwnd, DWORD processId);

// ============================================================================
// SELF-DESTRUCT
// ============================================================================

/// Deletes the current executable on exit.
void SelfDelete();

/// Writes an encrypted startup confirmation file for the loader.
bool WriteLoaderStartupConfirmation();

// ============================================================================
// CRASH HANDLING
// ============================================================================

/// Displays a crash reason (currently a no-op).
void ShowCrashReason(const wchar_t* reason);

/// Installs unhandled exception filters and terminate handlers.
void InstallCrashReasonHandlers();
