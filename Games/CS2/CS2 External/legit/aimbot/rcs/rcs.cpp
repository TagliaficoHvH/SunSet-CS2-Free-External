#include <Windows.h>
#include <thread>
#include <cmath>
#include "rcs.h"
#include "../aimbot.h"
#include "../../../cs/settings/CheckboxKeybinds.h"

namespace RCS {

static float GetSensitivity(Memory& mem, uintptr_t client) {
    if (!offset::dwSensitivity || !offset::dwSensitivity_sensitivity)
        return 1.0f;

    uintptr_t sensPtr = mem.Read<uintptr_t>(client + offset::dwSensitivity);
    if (!sensPtr)
        return 1.0f;

    float sens = mem.Read<float>(sensPtr + offset::dwSensitivity_sensitivity);
    if (sens <= 0.0001f || !std::isfinite(sens))
        return 1.0f;

    return sens;
}

static bool GetAimPunch(Memory& mem, uintptr_t localPlayer, Vector22& punch) {
    uintptr_t pAimPunchServices = mem.Read<uintptr_t>(localPlayer + offset::m_pAimPunchServices);
    if (!pAimPunchServices)
        return false;

    CAimPunchVector cache = mem.Read<CAimPunchVector>(pAimPunchServices + 0x88);
    if (cache.count == 0 || cache.count > 0xFFFF || cache.data == 0)
        return false;

    uintptr_t lastEntry = cache.data + (cache.count - 1) * sizeof(Vector33);
    Vector33 currentPunch = mem.Read<Vector33>(lastEntry);
    punch.x = currentPunch.x;
    punch.y = currentPunch.y;
    return true;
}

void UpdateAngles(Memory& mem, uintptr_t localPlayer, Vector22& angles) {
    Vector22 punch = { 0.0f, 0.0f };
    if (GetAimPunch(mem, localPlayer, punch)) {
        angles = punch;
    }
}

void RecoilControl(Memory& mem, std::uintptr_t client, uintptr_t localPlayer) {
    if (!g_Settings.rcs.enabled)
        return;

    static Vector22 OldPunch = { 0.0f, 0.0f };

    int shotsFired = mem.Read<int>(localPlayer + offset::m_iShotsFired);
    if (shotsFired > g_Settings.rcs.startBullet) {
        Vector22 aimPunchAngle = { 0.0f, 0.0f };
        if (!GetAimPunch(mem, localPlayer, aimPunchAngle)) {
            return;
        }

        Vector22 viewAngles = mem.Read<Vector22>(localPlayer + offset::v_angle);

        // DragonBurn delta calculation:
        // Vec2 delta = viewAngles - (viewAngles + (OldPunch - (AimPunchAngle * 2.f)));
        // Simplifying: (AimPunchAngle * 2.f) - OldPunch
        Vector22 delta;
        delta.x = (aimPunchAngle.x * 2.0f) - OldPunch.x;
        delta.y = (aimPunchAngle.y * 2.0f) - OldPunch.y;

        float sensitivity = GetSensitivity(mem, client);

        float yawScale = g_Settings.rcs.yawScale;
        float pitchScale = g_Settings.rcs.pitchScale;

        // Weapon-specific or global strength scaling
        uint16_t weaponId = GetCurrentWeaponIndex(mem, client, localPlayer);
        auto it = g_Settings.triggerbot.weaponConfigs.find(weaponId);
        if (it != g_Settings.triggerbot.weaponConfigs.end() && it->second.enabled && it->second.rcsEnabled) {
            float factor = it->second.rcsStrength / 100.0f;
            yawScale *= factor;
            pitchScale *= factor;
        } else if (g_Settings.rcs.strength < 100.0f) {
            float factor = g_Settings.rcs.strength / 100.0f;
            yawScale *= factor;
            pitchScale *= factor;
        }

        int MouseX = static_cast<int>(std::round((delta.y * yawScale / sensitivity) / 0.011f));
        int MouseY = static_cast<int>(std::round((delta.x * pitchScale / sensitivity) / 0.011f));

        if (GetAsyncKeyState(VK_LBUTTON) & 0x8000) {
            mouse_event(MOUSEEVENTF_MOVE, MouseX, -MouseY, 0, 0);
            OldPunch.x = aimPunchAngle.x * 2.0f;
            OldPunch.y = aimPunchAngle.y * 2.0f;
        }
    } else {
        OldPunch = { 0.0f, 0.0f };
    }
}

} // namespace RCS

void HandleRCS(Memory& mem, std::uintptr_t client) {
    while (true) {
        if (!g_Settings.rcs.enabled || IsCheckboxFeatureActive("Semi-Rage")) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        uintptr_t localPlayer = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
        if (!localPlayer) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        RCS::RecoilControl(mem, client, localPlayer);

        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}