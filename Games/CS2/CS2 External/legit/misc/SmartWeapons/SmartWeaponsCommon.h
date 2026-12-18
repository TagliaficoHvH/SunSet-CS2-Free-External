#pragma once

#include <Windows.h>
#include <chrono>
#include <thread>

#include "../../../Core/Application.h"
#include "../../../Core/AppState.h"

namespace SmartWeaponsCommon {
    inline void SendKey(WORD vk, bool down) {
        INPUT input{};
        input.type = INPUT_KEYBOARD;
        input.ki.wVk = vk;
        input.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
        SendInput(1, &input, sizeof(INPUT));
    }

    inline void PerformQuickSwitch(int knifeVk, int primaryVk) {
        SendKey(static_cast<WORD>(knifeVk), true);
        SendKey(static_cast<WORD>(knifeVk), false);
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
        SendKey(static_cast<WORD>(primaryVk), true);
        SendKey(static_cast<WORD>(primaryVk), false);
    }

    inline HWND GetCS2Window() {
        static HWND hwnd = nullptr;
        if (!hwnd || !IsWindow(hwnd))
            hwnd = FindWindowA(NULL, "Counter-Strike 2");
        if (!hwnd)
            hwnd = FindCS2Window();
        return hwnd;
    }

    inline bool ShouldRunFeature(int featureKey) {
        if (g_AppState.guiActive)
            return false;

        HWND hwnd = GetCS2Window();
        if (!hwnd)
            return false;

        HWND fg = GetForegroundWindow();
        if (!fg || fg != hwnd)
            return false;

        if (featureKey != 0 && featureKey != static_cast<int>(ImGuiKey_None)) {
            if (!(GetAsyncKeyState(featureKey) & 0x8000))
                return false;
        }

        return true;
    }
}
