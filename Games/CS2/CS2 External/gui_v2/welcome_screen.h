#pragma once

#include "../ImGui/imgui.h"
#include <windows.h>

namespace WelcomeScreen {
    // Renders the animated welcome screen. Returns true if the welcome screen is actively rendering.
    bool Render(HWND window);

    // Triggers the welcome screen to play from the beginning
    void Trigger();

    // Checks if the welcome screen is currently active
    bool IsActive();
}
