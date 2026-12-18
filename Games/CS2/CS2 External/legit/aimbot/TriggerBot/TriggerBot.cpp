#include <Windows.h>
#include <thread>
#include "triggerbot.h"
#include "../aimbot.h"
#include "../../../cs/offsets/offsets.h"
#include "../../../cs/settings/CheckboxKeybinds.h"

void HandleTriggerBot(Memory& mem, std::uintptr_t client)
{
    while (true)
    {
        if (IsCheckboxFeatureActive("Semi-Rage")) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }
        if (!IsCheckboxFeatureActive("Triggerbot")) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            continue;
        }

        // Datos del jugador local
        uintptr_t local_player = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
        if (!local_player) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            continue;
        }

        uintptr_t entity_list = mem.Read<uintptr_t>(client + offset::dwEntityList);
        int localTeam = mem.Read<int>(local_player + offset::m_iTeamNum);

        int crosshair_entity_index = mem.Read<int>(local_player + offset::m_iIDEntIndex);
        if (crosshair_entity_index < 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            continue;
        }

        uintptr_t listEntry = mem.Read<uintptr_t>(entity_list + 0x8 * (crosshair_entity_index >> 9) + 0x10);
        uintptr_t entity = mem.Read<uintptr_t>(listEntry + 0x70 * (crosshair_entity_index & 0x1FF));
        if (!entity) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            continue;
        }

        int entityTeam = mem.Read<int>(entity + offset::m_iTeamNum);
        int entityHealth = mem.Read<int>(entity + offset::m_iHealth);
        if (entityTeam == localTeam || entityHealth <= 0 || entityHealth > 100) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            continue;
        }

        // Obtener delays efectivos (por arma si está configurado)
        uint16_t weaponId = GetCurrentWeaponIndex(mem, client, local_player);
        float delayBefore = g_Settings.triggerbot.GetEffectiveDelayBefore(weaponId);
        float delayAfter = g_Settings.triggerbot.GetEffectiveDelayAfter(weaponId);

        std::this_thread::sleep_for(std::chrono::duration<float, std::milli>(delayBefore));

        INPUT input = { 0 };
        input.type = INPUT_MOUSE;
        input.mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
        SendInput(1, &input, sizeof(INPUT));
        input.mi.dwFlags = MOUSEEVENTF_LEFTUP;
        SendInput(1, &input, sizeof(INPUT));

        std::this_thread::sleep_for(std::chrono::duration<float, std::milli>(delayAfter));
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}