#include "QuickSwitch.h"

#include <chrono>
#include <thread>

#include "../../../cs/offsets/offsets.h"
#include "../../../cs/settings/Settings.h"
#include "../../aimbot/aimbot.h"
#include "../SmartWeapons/SmartWeaponsCommon.h"

namespace {
    // AWP (9) and SSG 08 / Scout (40)
    bool IsBoltActionSniper(uint16_t id) {
        return id == 9 || id == 40;
    }
}

void HandleQuickSwitch(Memory& mem, std::uintptr_t client) {
    using namespace std::chrono_literals;

    int lastShotsFired = -1;

    while (true) {
        auto& s = g_Settings.smartWeapons;

        if (!s.quickSwitch.enabled) {
            std::this_thread::sleep_for(50ms);
            continue;
        }

        if (!SmartWeaponsCommon::ShouldRunFeature(static_cast<int>(s.quickSwitch.key))) {
            lastShotsFired = -1;
            std::this_thread::sleep_for(10ms);
            continue;
        }

        if (offset::dwLocalPlayerPawn == 0) {
            std::this_thread::sleep_for(10ms);
            continue;
        }

        const uintptr_t localPawn = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
        if (!localPawn) {
            lastShotsFired = -1;
            std::this_thread::sleep_for(5ms);
            continue;
        }

        const int hp = mem.Read<int>(localPawn + offset::m_iHealth);
        if (hp <= 0) {
            lastShotsFired = -1;
            std::this_thread::sleep_for(10ms);
            continue;
        }

        const uint16_t weaponId = GetCurrentWeaponIndex(mem, client, localPawn);
        if (!IsBoltActionSniper(weaponId)) {
            lastShotsFired = -1;
            std::this_thread::sleep_for(5ms);
            continue;
        }

        if (offset::m_iShotsFired == 0) {
            std::this_thread::sleep_for(5ms);
            continue;
        }

        const int shotsFired = mem.Read<int>(localPawn + offset::m_iShotsFired);

        if (lastShotsFired == -1) {
            lastShotsFired = shotsFired;
        }
        else if (shotsFired != lastShotsFired && shotsFired >= 0) {
            // Shots fired changed: fire quickswitch immediately.
            // We trigger on any change (increase or reset) to catch rapid successive shots
            // and to be resilient if the counter resets between reads.
            if (shotsFired > lastShotsFired || (lastShotsFired > 0 && shotsFired == 0)) {
                SmartWeaponsCommon::PerformQuickSwitch(s.knifeKey, s.primaryKey);
            }
            lastShotsFired = shotsFired;
        }

        std::this_thread::sleep_for(1ms);
    }
}
