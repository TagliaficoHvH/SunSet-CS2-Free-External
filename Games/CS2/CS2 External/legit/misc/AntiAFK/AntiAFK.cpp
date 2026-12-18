#include "AntiAFK.h"
#include "../../../cs/settings/Settings.h"
#include "../../../cs/offsets/offsets.h"
#include "../../../Core/AppState.h"

#include <Windows.h>
#include <thread>
#include <chrono>

void HandleAntiAFK(Memory& mem, std::uintptr_t client) {
    auto lastActionTime = std::chrono::steady_clock::now();

    while (true) {
        if (!g_Settings.antiAfk.enabled) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            lastActionTime = std::chrono::steady_clock::now();
            continue;
        }

        // Only active when game is focused and menu is not open
        HWND fg = GetForegroundWindow();
        if (!fg || g_AppState.guiActive) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }

        // Check if user has performed any input recently using Windows GetLastInputInfo
        LASTINPUTINFO lii = { sizeof(LASTINPUTINFO) };
        if (GetLastInputInfo(&lii)) {
            const DWORD idleMs = GetTickCount() - lii.dwTime;
            const DWORD thresholdMs = static_cast<DWORD>(g_Settings.antiAfk.intervalSeconds * 1000);
            if (idleMs < thresholdMs) {
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                lastActionTime = std::chrono::steady_clock::now();
                continue;
            }
        }

        // Check in-game condition if required
        if (g_Settings.antiAfk.inGameOnly) {
            if (offset::dwLocalPlayerPawn == 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
                continue;
            }

            uintptr_t localPawn = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
            if (!localPawn) {
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
                continue;
            }

            int hp = mem.Read<int>(localPawn + offset::m_iHealth);
            if (hp <= 0 || hp > 100) {
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
                continue;
            }
        }

        auto now = std::chrono::steady_clock::now();
        auto elapsedSec = std::chrono::duration_cast<std::chrono::seconds>(now - lastActionTime).count();
        if (elapsedSec >= g_Settings.antiAfk.intervalSeconds) {
            // Send subtle +1 and -1 mouse displacement to refresh engine input without displacing crosshair
            INPUT inputs[2] = {};
            inputs[0].type = INPUT_MOUSE;
            inputs[0].mi.dwFlags = MOUSEEVENTF_MOVE;
            inputs[0].mi.dx = 1;
            inputs[0].mi.dy = 0;

            inputs[1].type = INPUT_MOUSE;
            inputs[1].mi.dwFlags = MOUSEEVENTF_MOVE;
            inputs[1].mi.dx = -1;
            inputs[1].mi.dy = 0;

            SendInput(1, &inputs[0], sizeof(INPUT));
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            SendInput(1, &inputs[1], sizeof(INPUT));

            lastActionTime = std::chrono::steady_clock::now();
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
}
