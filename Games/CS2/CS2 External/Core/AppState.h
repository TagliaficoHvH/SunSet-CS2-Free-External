#pragma once

#include <chrono>

// ============================================================================
// APPLICATION STATE
// ============================================================================
struct AppState {
    bool guiActive = true;
    bool info = false;
    int selectedConfig = 0;
    char newConfigName[64] = "";
    int frameCount = 0;
    int fps = 0;
    int guiActiveTab = 0;
    float menuAlpha = 0.0f;
    bool welcomeActive = true;
    float welcomeAlpha = 0.0f;
    float welcomeTimer = 0.0f;
    bool welcomeFadingOut = false;
    std::chrono::time_point<std::chrono::steady_clock> lastTime = std::chrono::steady_clock::now();

    void UpdateFPS() {
        frameCount++;
        auto currentTime = std::chrono::steady_clock::now();
        std::chrono::duration<float> elapsed = currentTime - lastTime;

        if (elapsed.count() >= 1.0f) {
            fps = frameCount;
            frameCount = 0;
            lastTime = currentTime;
        }
    }
};

extern AppState g_AppState;
