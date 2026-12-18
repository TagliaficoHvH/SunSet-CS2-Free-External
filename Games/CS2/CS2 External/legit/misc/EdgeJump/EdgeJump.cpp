#include "EdgeJump.h"

#include <chrono>
#include <thread>
#include <cmath>
#include <Windows.h>

#include "../../../cs/offsets/offsets.h"
#include "../../../cs/vectors/vector.h"
#include "../../../cs/settings/Settings.h"
#include "../../../Core/Application.h"
#include "../../../Core/AppState.h"
#include "../../vischeck/vischeck_manager.h"
#include "../MovementUtils.h"

namespace {
    constexpr int FL_ONGROUND = 1 << 0;
    constexpr int MOVETYPE_LADDER = 9;
    constexpr int MOVETYPE_NOCLIP = 8;

    // Same jump mechanism as BHop: direct window messages for keyboard keys and
    // SendInput wheel scroll for mouse wheel binds.
    inline void TriggerEdgeJump(HWND hwnd, const JumpKey& key) {
        if (!key.IsValid())
            return;
        if (key.IsKeyboard()) {
            SendMessage(hwnd, WM_KEYUP, key.vkCode, 0);
            SendMessage(hwnd, WM_KEYDOWN, key.vkCode, 0);
        }
        else if (key.IsWheel()) {
            MovementUtils::SimulateJumpTap(key);
        }
    }

    inline void ReleaseEdgeJump(HWND hwnd, const JumpKey& key) {
        if (key.IsKeyboard())
            SendMessage(hwnd, WM_KEYUP, key.vkCode, 0);
    }

    // Duck is usually a keyboard bind (Ctrl/Shift/C). Use the same window-message
    // approach as jump; mouse wheel is supported as a fallback via SendInput.
    inline void TriggerDuck(HWND hwnd, const JumpKey& key) {
        if (!key.IsValid() || !hwnd || !IsWindow(hwnd))
            return;
        if (key.IsKeyboard()) {
            SendMessage(hwnd, WM_KEYUP, key.vkCode, 0);
            SendMessage(hwnd, WM_KEYDOWN, key.vkCode, 0);
        }
        else {
            MovementUtils::SimulateJumpTap(key);
        }
    }

    inline void ReleaseDuck(HWND hwnd, const JumpKey& key) {
        if (key.IsKeyboard() && hwnd && IsWindow(hwnd))
            SendMessage(hwnd, WM_KEYUP, key.vkCode, 0);
    }
}

void HandleEdgeJump(Memory& mem, std::uintptr_t client) {
    using namespace std::chrono_literals;

    HWND hwnd_cs2 = nullptr;
    bool didDuck = false;
    bool wasAirborne = false;
    bool jumping = false;
    bool toggleActive = false;
    bool prevToggleKeyDown = false;
    auto jumpStartTime = std::chrono::steady_clock::now();
    auto duckStartTime = std::chrono::steady_clock::now();

    // Ground-state history to make edge detection robust against missed frames.
    // onGroundHistory[0] is the most recent sample, older samples follow.
    constexpr std::size_t kGroundHistorySize = 4;
    bool onGroundHistory[kGroundHistorySize] = { false, false, false, false };

    while (true) {
        auto& s = g_Settings.edgeJump;

        if (!s.enabled) {
            if (didDuck) {
                ReleaseDuck(hwnd_cs2, s.duckKey);
                didDuck = false;
                wasAirborne = false;
            }
            if (jumping && hwnd_cs2 && IsWindow(hwnd_cs2)) {
                ReleaseEdgeJump(hwnd_cs2, g_Settings.misc.movementJumpKey);
                jumping = false;
            }
            toggleActive = false;
            prevToggleKeyDown = false;
            for (auto& g : onGroundHistory) g = false;
            std::this_thread::sleep_for(50ms);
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

        // Only active if game window is in foreground and ImGui menu is closed
        HWND fg = GetForegroundWindow();
        if (!fg || g_AppState.guiActive || fg != hwnd_cs2) {
            if (didDuck) {
                ReleaseDuck(hwnd_cs2, s.duckKey);
                didDuck = false;
                wasAirborne = false;
            }
            if (jumping) {
                ReleaseEdgeJump(hwnd_cs2, g_Settings.misc.movementJumpKey);
                jumping = false;
            }
            for (auto& g : onGroundHistory) g = false;
            std::this_thread::sleep_for(10ms);
            continue;
        }

        // Activation: mode 2 = Always, 0 = Hold, 1 = Toggle
        const int vkCode = static_cast<int>(s.key);
        bool keyHeld = false;
        if (s.mode == 2 || vkCode == 0 || vkCode == static_cast<int>(ImGuiKey_None)) {
            keyHeld = true;
        }
        else {
            const bool keyDown = (GetAsyncKeyState(vkCode) & 0x8000) != 0;
            if (s.mode == 0) { // Hold
                keyHeld = keyDown;
            }
            else { // Toggle
                if (keyDown && !prevToggleKeyDown)
                    toggleActive = !toggleActive;
                prevToggleKeyDown = keyDown;
                keyHeld = toggleActive;
            }
        }

        if (!keyHeld) {
            if (didDuck) {
                ReleaseDuck(hwnd_cs2, s.duckKey);
                didDuck = false;
                wasAirborne = false;
            }
            if (jumping && hwnd_cs2 && IsWindow(hwnd_cs2)) {
                ReleaseEdgeJump(hwnd_cs2, g_Settings.misc.movementJumpKey);
                jumping = false;
            }
            for (auto& g : onGroundHistory) g = false;
            std::this_thread::sleep_for(2ms);
            continue;
        }

        if (offset::dwLocalPlayerPawn == 0 || offset::m_fFlags == 0) {
            std::this_thread::sleep_for(10ms);
            continue;
        }

        const uintptr_t localPawn = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
        if (!localPawn) {
            for (auto& g : onGroundHistory) g = false;
            std::this_thread::sleep_for(5ms);
            continue;
        }

        const int hp = mem.Read<int>(localPawn + offset::m_iHealth);
        if (hp <= 0) {
            if (didDuck) {
                ReleaseDuck(hwnd_cs2, s.duckKey);
                didDuck = false;
                wasAirborne = false;
            }
            if (jumping && hwnd_cs2 && IsWindow(hwnd_cs2)) {
                ReleaseEdgeJump(hwnd_cs2, g_Settings.misc.movementJumpKey);
                jumping = false;
            }
            for (auto& g : onGroundHistory) g = false;
            std::this_thread::sleep_for(10ms);
            continue;
        }

        // Avoid triggering on ladders or in noclip
        if (offset::m_MoveType) {
            const int moveType = mem.Read<int>(localPawn + offset::m_MoveType);
            if (moveType == MOVETYPE_LADDER || moveType == MOVETYPE_NOCLIP) {
                for (auto& g : onGroundHistory) g = false;
                std::this_thread::sleep_for(5ms);
                continue;
            }
        }

        // Read ground status: FL_ONGROUND (bit 0 of m_fFlags)
        const int flags = mem.Read<int>(localPawn + offset::m_fFlags);
        const bool onGround = (flags & FL_ONGROUND) != 0;

        // Update ground-state history
        for (std::size_t i = kGroundHistorySize - 1; i > 0; --i)
            onGroundHistory[i] = onGroundHistory[i - 1];
        onGroundHistory[0] = onGround;

        // Consider "was on ground" if any recent sample (except current) was on ground.
        bool wasOnGround = false;
        for (std::size_t i = 1; i < kGroundHistorySize; ++i) {
            if (onGroundHistory[i]) {
                wasOnGround = true;
                break;
            }
        }

        // Read player velocity
        Vector3 vel = { 0.0f, 0.0f, 0.0f };
        if (offset::m_vecVelocity) {
            vel = mem.Read<Vector3>(localPawn + offset::m_vecVelocity);
        }
        float speed2D = std::sqrt(vel.x * vel.x + vel.y * vel.y);
        const bool isMoving = speed2D > 5.0f;

        auto now = std::chrono::steady_clock::now();
        auto msSinceJump = std::chrono::duration_cast<std::chrono::milliseconds>(now - jumpStartTime).count();

        // Release keyboard jump button after 20ms to allow future edge jumps.
        // Mouse wheel inputs are momentary and do not require a release event.
        if (jumping && g_Settings.misc.movementJumpKey.IsKeyboard() && msSinceJump >= 20) {
            if (hwnd_cs2 && IsWindow(hwnd_cs2))
                ReleaseEdgeJump(hwnd_cs2, g_Settings.misc.movementJumpKey);
            jumping = false;
        }

        // Predictive edge detection using map geometry when available.
        // This triggers while the player is still on ground but about to run off a ledge.
        bool edgePredicted = false;
        std::string predictDebug;
        if (VisCheck_HasMap() && onGround && isMoving && vel.z <= 50.0f && msSinceJump > 200) {
            Vector3 origin{ 0.0f, 0.0f, 0.0f };
            if (offset::m_vOldOrigin) {
                origin = mem.Read<Vector3>(localPawn + offset::m_vOldOrigin);
            }
            else if (offset::m_vecOrigin) {
                origin = mem.Read<Vector3>(localPawn + offset::m_vecOrigin);
            }
            if (std::isfinite(origin.x) && std::isfinite(origin.y) && std::isfinite(origin.z)) {
                edgePredicted = VisCheck_PredictEdge(origin, vel, 8.0f, &predictDebug);
            }
            else {
                predictDebug = "origin invalid";
            }
        }

        // Fallback: classic flag-based detection when no map geometry is loaded.
        bool edgeByFlags = !VisCheck_HasMap() && wasOnGround && !onGround && isMoving && vel.z <= 50.0f && msSinceJump > 200;

        if ((edgePredicted || edgeByFlags) && msSinceJump > 200) {
            if (hwnd_cs2 && IsWindow(hwnd_cs2))
                TriggerEdgeJump(hwnd_cs2, g_Settings.misc.movementJumpKey);
            jumping = true;
            jumpStartTime = now;

            if (s.duckInAir && s.duckKey.IsValid()) {
                TriggerDuck(hwnd_cs2, s.duckKey);
                didDuck = true;
                wasAirborne = false;
                duckStartTime = now;
            }
        }

        // Release duck once the player has left the ground and then lands again,
        // or after a safety timeout.
        if (didDuck) {
            if (!onGround) {
                wasAirborne = true;
            }
            constexpr auto kMaxDuckAirTime = std::chrono::milliseconds(2000);
            bool landed = onGround && wasAirborne;
            bool timeout = (now - duckStartTime) > kMaxDuckAirTime;
            if (landed || timeout) {
                ReleaseDuck(hwnd_cs2, s.duckKey);
                didDuck = false;
                wasAirborne = false;
            }
        }

        std::this_thread::sleep_for(500us);
    }
}
