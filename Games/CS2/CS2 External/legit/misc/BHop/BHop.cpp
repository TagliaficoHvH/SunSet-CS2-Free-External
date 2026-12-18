#include "BHop.h"

#include <chrono>
#include <thread>
#include <Windows.h>

#include "../../../cs/offsets/offsets.h"
#include "../../../cs/settings/Settings.h"
#include "../../../Core/AppState.h"
#include "../../../Core/Application.h"
#include "../MovementUtils.h"

void HandleBHop(Memory& mem, std::uintptr_t client) {
    using namespace std::chrono_literals;

    HWND hwnd_cs2 = nullptr;
    ULONGLONG lastJumped = GetTickCount64();
    bool wasHeld = false;

    while (true) {
        auto& s = g_Settings.bhop;

        if (!s.enabled) {
            if (wasHeld && hwnd_cs2 && IsWindow(hwnd_cs2)) {
                if (g_Settings.misc.movementJumpKey.IsKeyboard())
                    SendMessage(hwnd_cs2, WM_KEYUP, g_Settings.misc.movementJumpKey.vkCode, 0);
                wasHeld = false;
            }
            std::this_thread::sleep_for(50ms);
            continue;
        }

        // If SunSet menu is open, don't execute bhop so typing/editing isn't affected
        if (g_AppState.guiActive) {
            if (wasHeld && hwnd_cs2 && IsWindow(hwnd_cs2)) {
                if (g_Settings.misc.movementJumpKey.IsKeyboard())
                    SendMessage(hwnd_cs2, WM_KEYUP, g_Settings.misc.movementJumpKey.vkCode, 0);
                wasHeld = false;
            }
            std::this_thread::sleep_for(20ms);
            continue;
        }

        // Check activation key (defaults to Spacebar if no custom key is assigned)
        const int vkCode = (s.key != ImGuiKey_None && static_cast<int>(s.key) != 0)
            ? static_cast<int>(s.key)
            : VK_SPACE;

        const bool keyPressed = (GetAsyncKeyState(vkCode) & 0x8000) != 0;
        if (!keyPressed) {
            if (wasHeld && hwnd_cs2 && IsWindow(hwnd_cs2)) {
                if (g_Settings.misc.movementJumpKey.IsKeyboard())
                    SendMessage(hwnd_cs2, WM_KEYUP, g_Settings.misc.movementJumpKey.vkCode, 0);
                wasHeld = false;
            }
            std::this_thread::sleep_for(2ms);
            continue;
        }

        // Cache / refresh CS2 window handle
        if (!hwnd_cs2 || !IsWindow(hwnd_cs2)) {
            hwnd_cs2 = FindWindowA(NULL, "Counter-Strike 2");
            if (!hwnd_cs2) {
                hwnd_cs2 = FindCS2Window();
            }
            if (!hwnd_cs2) {
                std::this_thread::sleep_for(50ms);
                continue;
            }
        }

        // Ensure CS2 is the active foreground window
        HWND fg = GetForegroundWindow();
        if (fg != hwnd_cs2) {
            std::this_thread::sleep_for(10ms);
            continue;
        }

        if (offset::dwLocalPlayerPawn == 0 || offset::m_fFlags == 0) {
            std::this_thread::sleep_for(10ms);
            continue;
        }

        const uintptr_t localPawn = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
        if (!localPawn) {
            std::this_thread::sleep_for(5ms);
            continue;
        }

        const int hp = mem.Read<int>(localPawn + offset::m_iHealth);
        if (hp <= 0) {
            std::this_thread::sleep_for(20ms);
            continue;
        }

        const int team = mem.Read<int>(localPawn + offset::m_iTeamNum);
        if (team != 2 && team != 3) {
            std::this_thread::sleep_for(20ms);
            continue;
        }

        // DragonBurn: bit 0 of m_fFlags is FL_ONGROUND (1 << 0)
        const int flags = mem.Read<int>(localPawn + offset::m_fFlags);
        const bool onGround = (flags & (1 << 0)) != 0;

        ULONGLONG currentTick = GetTickCount64();
        const ULONGLONG minDelay = static_cast<ULONGLONG>(s.delayMs >= 0 ? s.delayMs : 15);

        if (onGround) {
            if (currentTick - lastJumped >= minDelay) {
                const auto& jumpKey = g_Settings.misc.movementJumpKey;
                if (jumpKey.IsKeyboard()) {
                    // Use direct window messages for keyboard keys so the physical
                    // key state (e.g. the player still holding space) doesn't interfere.
                    SendMessage(hwnd_cs2, WM_KEYUP, jumpKey.vkCode, 0);
                    SendMessage(hwnd_cs2, WM_KEYDOWN, jumpKey.vkCode, 0);
                }
                else if (jumpKey.IsWheel()) {
                    // Mouse wheel jumps are momentary scroll ticks.
                    MovementUtils::SimulateJumpTap(jumpKey);
                }
                lastJumped = currentTick;
                wasHeld = true;
            }
        }

        std::this_thread::sleep_for(1ms);
    }
}
