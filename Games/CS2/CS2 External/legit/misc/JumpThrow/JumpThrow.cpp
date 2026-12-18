#include <thread>
#include <chrono>
#include <Windows.h>

#include "JumpThrow.h"
#include "../MovementUtils.h"
#include "../../../Core/AppState.h"
#include "../../../Core/Application.h"

void HandleJumpThrow(Memory& mem, std::uintptr_t client) {
    bool wasKeyPressed = false;
    HWND hwnd_cs2 = nullptr;

    while (true) {
        if (!g_Settings.misc.jumpThrow) {
            wasKeyPressed = false;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        // Don't trigger while the menu is open
        if (g_AppState.guiActive) {
            wasKeyPressed = false;
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            continue;
        }

        // Cache / refresh CS2 window handle
        if (!hwnd_cs2 || !IsWindow(hwnd_cs2)) {
            hwnd_cs2 = FindWindowA(NULL, "Counter-Strike 2");
            if (!hwnd_cs2) {
                hwnd_cs2 = FindCS2Window();
            }
            if (!hwnd_cs2) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                continue;
            }
        }

        // Only active when CS2 is the foreground window
        HWND fg = GetForegroundWindow();
        if (fg != hwnd_cs2) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        const int vkCode = static_cast<int>(g_Settings.misc.jumpThrowKey);
        const bool keyDown = (vkCode != 0) && ((GetAsyncKeyState(vkCode) & 0x8000) != 0);

        if (keyDown && !wasKeyPressed) {
            // Mantener presionado el click izquierdo (M1)
            INPUT mouseInput = { 0 };
            mouseInput.type = INPUT_MOUSE;
            mouseInput.mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
            SendInput(1, &mouseInput, sizeof(INPUT));

            // Esperar 1 segundo
            std::this_thread::sleep_for(std::chrono::milliseconds(1000));

            // Simular la tecla de salto configurada por el usuario (tecla o ruedita)
            MovementUtils::SimulateJumpTap(g_Settings.misc.movementJumpKey);

            // Esperar para la cuspide del salto
            std::this_thread::sleep_for(std::chrono::milliseconds(150));

            // Soltar el click izquierdo (M1)
            mouseInput.mi.dwFlags = MOUSEEVENTF_LEFTUP;
            SendInput(1, &mouseInput, sizeof(INPUT));

            wasKeyPressed = true;
        }

        // Resetear el estado cuando se suelta la tecla
        if (!keyDown) {
            wasKeyPressed = false;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}
