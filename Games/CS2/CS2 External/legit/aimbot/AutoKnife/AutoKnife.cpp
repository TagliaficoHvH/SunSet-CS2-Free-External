#include "AutoKnife.h"
#include "../aimbot.h"
#include "../../../cs/settings/Settings.h"
#include "../../../cs/settings/CheckboxKeybinds.h"
#include "../../../cs/offsets/offsets.h"
#include "../../../Core/AppState.h"
#include "../../../cs/vectors/vector.h"

#include <Windows.h>
#include <thread>
#include <chrono>
#include <cmath>
#include <algorithm>

namespace {
    inline float NormalizeAngle(float a) {
        while (a > 180.0f) a -= 360.0f;
        while (a < -180.0f) a += 360.0f;
        return a;
    }

    inline bool IsWeaponKnife(uint16_t id) {
        // Default CS2 knives: 41 (knife), 42 (knife_ct), 59 (knife_t)
        // Melee / danger zone: 74, 75, 76, 78, 80 (ghost knife)
        // Community / rare skin knives: 500 - 550
        if (id == 41 || id == 42 || id == 59 || id == 74 || id == 75 || id == 76 || id == 78 || id == 80)
            return true;
        if (id >= 500 && id <= 550)
            return true;
        return false;
    }
}

void HandleAutoKnife(Memory& mem, std::uintptr_t client) {
    while (true) {
        if (!IsCheckboxFeatureActive("Auto Knife")) {
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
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

        // Verify that the local player is currently holding a knife
        uint16_t weaponId = GetCurrentWeaponIndex(mem, client, localPawn);
        if (!IsWeaponKnife(weaponId)) {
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
        Vector3 localViewAngles = mem.Read<Vector3>(client + offset::dwViewAngles);

        bool targetFound = false;
        bool useRightClick = false;

        // Method 1: Engine crosshair entity index check (fast raytrace)
        int crosshairId = mem.Read<int>(localPawn + offset::m_iIDEntIndex);
        if (crosshairId >= 0) {
            uintptr_t listEntry = mem.Read<uintptr_t>(entityList + 0x8 * (crosshairId >> 9) + 0x10);
            uintptr_t targetEntity = mem.Read<uintptr_t>(listEntry + 0x70 * (crosshairId & 0x1FF));
            if (targetEntity) {
                int targetTeam = mem.Read<int>(targetEntity + offset::m_iTeamNum);
                int targetHealth = mem.Read<int>(targetEntity + offset::m_iHealth);

                bool validTeam = !g_Settings.autoKnife.teamCheck || (targetTeam != localTeam);
                if (validTeam && targetHealth > 0 && targetHealth <= 100) {
                    Vector3 targetPos = mem.Read<Vector3>(targetEntity + offset::m_vOldOrigin);
                    float dist = localPos.DistTo(targetPos);

                    if (dist <= g_Settings.autoKnife.distance) {
                        targetFound = true;
                        if (g_Settings.autoKnife.smartMode) {
                            // Backstab angle check: if facing same direction, backstab deals 150+ damage
                            Vector3 targetAngles = mem.Read<Vector3>(targetEntity + offset::m_angEyeAngles);
                            float yawDiff = fabsf(NormalizeAngle(localViewAngles.y - targetAngles.y));
                            bool isBackstab = (yawDiff <= 65.0f);

                            if (isBackstab || targetHealth <= 55) {
                                useRightClick = true;
                            }
                            else {
                                useRightClick = (dist <= 55.0f);
                            }
                        }
                        else {
                            useRightClick = (dist <= 55.0f);
                        }
                    }
                }
            }
        }

        // Method 2: Entity proximity scan if crosshair isn't directly hovered
        if (!targetFound) {
            view_matrix_t viewMatrix = mem.Read<view_matrix_t>(client + offset::dwViewMatrix);
            const Vector3 screenCenter(g_Settings.screen.width * 0.5f, g_Settings.screen.height * 0.5f, 0.0f);

            for (int i = 1; i <= 64; ++i) {
                uintptr_t listEntry = mem.Read<uintptr_t>(entityList + 0x8 * (i >> 9) + 0x10);
                if (!listEntry) continue;

                uintptr_t controller = mem.Read<uintptr_t>(listEntry + 0x70 * (i & 0x1FF));
                if (!controller) continue;

                uint32_t pawnHandle = mem.Read<uint32_t>(controller + offset::m_hPlayerPawn);
                if (!pawnHandle || pawnHandle == 0xFFFFFFFF) continue;

                int pawnIndex = pawnHandle & 0x1FF;
                uintptr_t pawnListEntry = mem.Read<uintptr_t>(entityList + 0x8 * ((pawnHandle & 0x7FFF) >> 9) + 0x10);
                if (!pawnListEntry) continue;

                uintptr_t enemyPawn = mem.Read<uintptr_t>(pawnListEntry + 0x70 * pawnIndex);
                if (!enemyPawn || enemyPawn == localPawn) continue;

                int enemyHealth = mem.Read<int>(enemyPawn + offset::m_iHealth);
                if (enemyHealth <= 0 || enemyHealth > 100) continue;

                int enemyTeam = mem.Read<int>(enemyPawn + offset::m_iTeamNum);
                if (g_Settings.autoKnife.teamCheck && enemyTeam == localTeam) continue;

                Vector3 enemyPos = mem.Read<Vector3>(enemyPawn + offset::m_vOldOrigin);
                float dist = localPos.DistTo(enemyPos);
                if (dist > g_Settings.autoKnife.distance) continue;

                // Check if target is on screen and within forward angle cone
                Vector3 screenPos = enemyPos.WTS(viewMatrix);
                if (!screenPos.IsValid()) continue;

                float screenDist = sqrtf(powf(screenPos.x - screenCenter.x, 2) + powf(screenPos.y - screenCenter.y, 2));
                if (screenDist > 180.0f) continue;

                targetFound = true;
                if (g_Settings.autoKnife.smartMode) {
                    Vector3 enemyAngles = mem.Read<Vector3>(enemyPawn + offset::m_angEyeAngles);
                    float yawDiff = fabsf(NormalizeAngle(localViewAngles.y - enemyAngles.y));
                    bool isBackstab = (yawDiff <= 65.0f);

                    if (isBackstab || enemyHealth <= 55) {
                        useRightClick = true;
                    }
                    else {
                        useRightClick = (dist <= 55.0f);
                    }
                }
                else {
                    useRightClick = (dist <= 55.0f);
                }
                break;
            }
        }

        if (targetFound) {
            INPUT input = { 0 };
            input.type = INPUT_MOUSE;
            if (useRightClick) {
                input.mi.dwFlags = MOUSEEVENTF_RIGHTDOWN;
                SendInput(1, &input, sizeof(INPUT));
                std::this_thread::sleep_for(std::chrono::milliseconds(15));
                input.mi.dwFlags = MOUSEEVENTF_RIGHTUP;
                SendInput(1, &input, sizeof(INPUT));
            }
            else {
                input.mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
                SendInput(1, &input, sizeof(INPUT));
                std::this_thread::sleep_for(std::chrono::milliseconds(15));
                input.mi.dwFlags = MOUSEEVENTF_LEFTUP;
                SendInput(1, &input, sizeof(INPUT));
            }

            // Cooldown between knife swings
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}
