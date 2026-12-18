#include "AutoZeus.h"
#include "../aimbot.h"
#include "../../../cs/settings/Settings.h"
#include "../../../cs/settings/CheckboxKeybinds.h"
#include "../../../cs/offsets/offsets.h"
#include "../../../Core/AppState.h"
#include "../../../cs/vectors/vector.h"

#include <Windows.h>
#include <thread>
#include <chrono>

namespace {
    inline bool IsWeaponZeus(uint16_t id) {
        // CS2 Zeus x27 definition index is 31
        return (id == 31);
    }
}

void HandleAutoZeus(Memory& mem, std::uintptr_t client) {
    while (true) {
        if (!IsCheckboxFeatureActive("Auto Zeus")) {
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
            continue;
        }

        // Only active when game is focused and menu is not opened
        HWND fg = GetForegroundWindow();
        if (!fg || g_AppState.guiActive) {
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
            continue;
        }

        if (offset::dwLocalPlayerPawn == 0 || offset::dwEntityList == 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            continue;
        }

        uintptr_t localPawn = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
        if (!localPawn) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }

        int localHealth = mem.Read<int>(localPawn + offset::m_iHealth);
        if (localHealth <= 0 || localHealth > 100) {
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
            continue;
        }

        // Check if currently holding Zeus x27
        uint16_t weaponId = GetCurrentWeaponIndex(mem, client, localPawn);
        if (!IsWeaponZeus(weaponId)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
            continue;
        }

        uintptr_t entityList = mem.Read<uintptr_t>(client + offset::dwEntityList);
        if (!entityList) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }

        int localTeam = mem.Read<int>(localPawn + offset::m_iTeamNum);
        Vector3 localPos = mem.Read<Vector3>(localPawn + offset::m_vOldOrigin);

        // Raytrace crosshair entity index check
        int crosshairId = mem.Read<int>(localPawn + offset::m_iIDEntIndex);
        if (crosshairId < 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            continue;
        }

        uintptr_t listEntry = mem.Read<uintptr_t>(entityList + 0x8 * (crosshairId >> 9) + 0x10);
        if (!listEntry) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            continue;
        }

        uintptr_t targetEntity = mem.Read<uintptr_t>(listEntry + 0x70 * (crosshairId & 0x1FF));
        if (!targetEntity) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            continue;
        }

        int targetTeam = mem.Read<int>(targetEntity + offset::m_iTeamNum);
        int targetHealth = mem.Read<int>(targetEntity + offset::m_iHealth);

        if (g_Settings.autoZeus.teamCheck && targetTeam == localTeam) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            continue;
        }

        if (targetHealth <= 0 || targetHealth > 100) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            continue;
        }

        Vector3 targetPos = mem.Read<Vector3>(targetEntity + offset::m_vOldOrigin);
        float dist = localPos.DistTo(targetPos);

        if (dist <= g_Settings.autoZeus.distance) {
            INPUT input = { 0 };
            input.type = INPUT_MOUSE;
            input.mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
            SendInput(1, &input, sizeof(INPUT));
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
            input.mi.dwFlags = MOUSEEVENTF_LEFTUP;
            SendInput(1, &input, sizeof(INPUT));

            // Prevent repeated firing during Zeus recharge
            std::this_thread::sleep_for(std::chrono::milliseconds(400));
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}
