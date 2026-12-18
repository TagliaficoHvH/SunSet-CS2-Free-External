#pragma once

#include <Windows.h>
#include "../../cs/settings/Settings.h"

namespace MovementUtils
{
    // Simulate pressing the configured in-game jump key.
    // For keyboard keys a KEYDOWN event is sent; for mouse wheel a single scroll tick is sent.
    inline void SimulateJumpPress(const JumpKey& key)
    {
        if (!key.IsValid())
            return;

        if (key.IsKeyboard())
        {
            INPUT input{};
            input.type = INPUT_KEYBOARD;
            input.ki.wVk = static_cast<WORD>(key.vkCode);
            input.ki.dwFlags = 0;
            SendInput(1, &input, sizeof(INPUT));
        }
        else
        {
            INPUT input{};
            input.type = INPUT_MOUSE;
            input.mi.dwFlags = MOUSEEVENTF_WHEEL;
            input.mi.mouseData = key.IsWheelUp() ? static_cast<DWORD>(120) : static_cast<DWORD>(-120);
            SendInput(1, &input, sizeof(INPUT));
        }
    }

    // Simulate releasing the configured in-game jump key.
    // Mouse wheel inputs are momentary and do not require a release event.
    inline void SimulateJumpRelease(const JumpKey& key)
    {
        if (!key.IsKeyboard())
            return;

        INPUT input{};
        input.type = INPUT_KEYBOARD;
        input.ki.wVk = static_cast<WORD>(key.vkCode);
        input.ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(1, &input, sizeof(INPUT));
    }

    // Convenience helper: press and immediately release a keyboard jump key.
    // For mouse wheel jump keys this simply sends one scroll tick.
    inline void SimulateJumpTap(const JumpKey& key)
    {
        SimulateJumpPress(key);
        if (key.IsKeyboard())
            SimulateJumpRelease(key);
    }
}
