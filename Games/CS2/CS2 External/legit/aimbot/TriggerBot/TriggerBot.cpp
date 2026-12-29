#include <Windows.h>
#include <thread>
#include "triggerbot.h"
#include "../aimbot.h"
#include "../../../cs/offsets/offsets.h"
#include "../../../cs/entity_list.h"
#include "../../../cs/game_globals.h"
#include "../../../cs/bone.hpp"
#include "../../../cs/settings/CheckboxKeybinds.h"
#include "../../vischeck/vischeck_manager.h"

// Auto-wall: when no enemy pawn is directly under the crosshair, scan for an
// enemy whose body projects within ~14px of the screen center AND whose ray
// from the local eye only crosses penetrable surfaces. The game's own
// crosshair index never reports pawns through walls, so this is the only
// way a wallbang shot can be triggered.
static bool AutoWallCrosshairTarget(Memory& mem, std::uintptr_t client,
                                    uintptr_t localPlayer, uintptr_t entityList, int localTeam)
{
    if (!g_Settings.triggerbot.autoWall || !VisCheck_HasMap())
        return false;

    view_matrix_t viewMatrix = GameGlobals::GetViewMatrix(mem, client);
    Vector3 lorigin = mem.Read<Vector3>(localPlayer + offset::m_vOldOrigin);
    Vector3 viewOffset = offset::m_vecViewOffset
        ? mem.Read<Vector3>(localPlayer + offset::m_vecViewOffset)
        : Vector3(0.0f, 0.0f, 64.0f);
    const Vector3 localEye = lorigin + viewOffset;

    const float cx = g_Settings.screen.width * 0.5f;
    const float cy = g_Settings.screen.height * 0.5f;
    constexpr float RADIUS_SQ = 14.0f * 14.0f;
    // Generous early-out margin: the head sits well above the chest point on
    // screen, so reject off-screen enemies before paying for the bone read.
    constexpr float EARLY_SQ = 74.0f * 74.0f;
    const float minDmg = g_Settings.triggerbot.minWallbangDamage;
    uint16_t weaponId = 0; // resolved lazily on first penetrable candidate

    for (int i = 1; i <= 64; i++) {
        uintptr_t ctrl = EntityList::GetEntity(mem, entityList, i);
        if (!ctrl) continue;
        uintptr_t pawn = EntityList::GetPawnFromController(mem, entityList, ctrl);
        if (!pawn || pawn == localPlayer) continue;
        if (mem.Read<int>(pawn + offset::m_iTeamNum) == localTeam) continue;
        int hp = mem.Read<int>(pawn + offset::m_iHealth);
        if (hp <= 0 || hp > 100) continue;

        Vector3 origin = mem.Read<Vector3>(pawn + offset::m_vOldOrigin);

        // Cheap reject: project the chest first — if even it is far outside
        // the crosshair area, the whole body is, so skip the bone read.
        Vector3 chestScr = (origin + Vector3(0.0f, 0.0f, 64.0f)).WTS(viewMatrix);
        if (!chestScr.IsValid() || chestScr.z < 0.01f) continue;
        {
            float ex = chestScr.x - cx, ey = chestScr.y - cy;
            if (ex * ex + ey * ey > EARLY_SQ) continue;
        }

        Vector3 pts[3];
        int n = 0;
        uintptr_t ba = EntityList::GetBoneArray(mem, pawn);
        if (ba) {
            Vector3 head = mem.Read<Vector3>(ba + bones::head * 32);
            if (head.IsValid()) pts[n++] = head;
        }
        pts[n++] = origin + Vector3(0.0f, 0.0f, 64.0f);
        pts[n++] = origin + Vector3(0.0f, 0.0f, 40.0f);

        for (int p = 0; p < n; p++) {
            Vector3 scr = pts[p].WTS(viewMatrix);
            if (!scr.IsValid() || scr.z < 0.01f) continue;
            float dx = scr.x - cx;
            float dy = scr.y - cy;
            if (dx * dx + dy * dy > RADIUS_SQ) continue;
            vischeck::VisPenetrationInfo pinfo;
            if (!weaponId) weaponId = GetCurrentWeaponIndex(mem, client, localPlayer);
            if (VisCheck_EstimateHitDamage(weaponId, localEye, pts[p], &pinfo) >= minDmg)
                return true;
        }
    }
    return false;
}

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
        uintptr_t local_player = GameGlobals::GetLocalPawn(mem, client);
        if (!local_player) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            continue;
        }

        uintptr_t entity_list = GameGlobals::GetEntityList(mem, client);
        int localTeam = mem.Read<int>(local_player + offset::m_iTeamNum);

        bool onEnemy = false;
        int crosshair_entity_index = mem.Read<int>(local_player + offset::m_iIDEntIndex);
        if (crosshair_entity_index >= 0) {
            uintptr_t entity = EntityList::GetEntity(mem, entity_list, crosshair_entity_index);
            if (entity) {
                int entityTeam = mem.Read<int>(entity + offset::m_iTeamNum);
                int entityHealth = mem.Read<int>(entity + offset::m_iHealth);
                onEnemy = !(entityTeam == localTeam || entityHealth <= 0 || entityHealth > 100);
            }
        }

        // No enemy under the crosshair: try the auto-wall fallback before giving up.
        if (!onEnemy && !AutoWallCrosshairTarget(mem, client, local_player, entity_list, localTeam)) {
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
