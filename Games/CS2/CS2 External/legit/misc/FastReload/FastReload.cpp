#include "FastReload.h"

#include <chrono>
#include <thread>

#include "../../../cs/offsets/offsets.h"
#include "../../../cs/settings/Settings.h"
#include "../../aimbot/aimbot.h"
#include "../SmartWeapons/SmartWeaponsCommon.h"

namespace {
    // Shotguns reload shell-by-shell; fast-reload cancel doesn't make sense for them.
    bool IsShellReloadShotgun(uint16_t id) {
        return id == 25 ||   // XM1014
               id == 27 ||   // MAG-7
               id == 29 ||   // Sawed-Off
               id == 35;     // Nova
    }

    // Pistols / secondary weapons
    bool IsSecondaryWeapon(uint16_t id) {
        return id == 1 ||    // Deagle
               id == 2 ||    // Dual Berettas
               id == 3 ||    // Five-SeveN
               id == 4 ||    // Glock
               id == 30 ||   // Tec-9
               id == 32 ||   // P2000
               id == 36 ||   // P250
               id == 61 ||   // USP-S
               id == 63 ||   // CZ75-Auto
               id == 64;     // R8 Revolver
    }
}

void HandleFastReload(Memory& mem, std::uintptr_t client) {
    using namespace std::chrono_literals;

    int lastClip1 = -1;
    bool wasReloading = false;
    bool reloadInProgress = false;
    uint16_t lastWeaponId = 0;

    while (true) {
        auto& s = g_Settings.smartWeapons;

        if (!s.fastReload.enabled) {
            std::this_thread::sleep_for(50ms);
            continue;
        }

        if (!SmartWeaponsCommon::ShouldRunFeature(static_cast<int>(s.fastReload.key))) {
            lastClip1 = -1;
            wasReloading = false;
            reloadInProgress = false;
            std::this_thread::sleep_for(10ms);
            continue;
        }

        if (offset::dwLocalPlayerPawn == 0) {
            lastClip1 = -1;
            wasReloading = false;
            reloadInProgress = false;
            std::this_thread::sleep_for(10ms);
            continue;
        }

        const uintptr_t localPawn = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
        if (!localPawn) {
            lastClip1 = -1;
            wasReloading = false;
            reloadInProgress = false;
            std::this_thread::sleep_for(5ms);
            continue;
        }

        const int hp = mem.Read<int>(localPawn + offset::m_iHealth);
        if (hp <= 0) {
            lastClip1 = -1;
            wasReloading = false;
            reloadInProgress = false;
            std::this_thread::sleep_for(10ms);
            continue;
        }

        const uintptr_t activeWeapon = GetActiveWeaponEntity(mem, client, localPawn);
        if (!activeWeapon) {
            lastClip1 = -1;
            wasReloading = false;
            reloadInProgress = false;
            std::this_thread::sleep_for(5ms);
            continue;
        }

        const uint16_t weaponId = GetCurrentWeaponIndex(mem, client, localPawn);
        if (weaponId != lastWeaponId) {
            lastWeaponId = weaponId;
            lastClip1 = -1;
            wasReloading = false;
            reloadInProgress = false;
        }

        if (offset::m_iClip1 == 0) {
            std::this_thread::sleep_for(10ms);
            continue;
        }

        const bool isReloading = (offset::m_bInReload != 0)
            ? mem.Read<bool>(activeWeapon + offset::m_bInReload)
            : false;

        // Detect reload animation start/end to scope our clip tracking.
        // This prevents false positives from ammo changes that aren't reloads.
        if (!wasReloading && isReloading) {
            // Reload animation just started
            reloadInProgress = true;
            lastClip1 = -1;
        }
        else if (wasReloading && !isReloading) {
            // Reload animation ended (or was cancelled)
            reloadInProgress = false;
            lastClip1 = -1;
        }
        wasReloading = isReloading;

        if (!reloadInProgress || IsShellReloadShotgun(weaponId)) {
            std::this_thread::sleep_for(2ms);
            continue;
        }

        const int clip1 = mem.Read<int>(activeWeapon + offset::m_iClip1);

        if (lastClip1 == -1) {
            lastClip1 = clip1;
        }
        else if (clip1 > lastClip1) {
            // Ammo increased while we were in a reload animation -> clip just got refilled.
            // Cancel the remaining animation by switching away and back.
            const int returnKey = IsSecondaryWeapon(weaponId)
                ? s.secondaryKey
                : s.primaryKey;

            SmartWeaponsCommon::PerformQuickSwitch(s.knifeKey, returnKey);
            lastClip1 = clip1;
        }
        else if (clip1 < lastClip1) {
            // Ammo decreased (e.g. cancelled reload and fired) -> just track it.
            lastClip1 = clip1;
        }

        std::this_thread::sleep_for(2ms);
    }
}
