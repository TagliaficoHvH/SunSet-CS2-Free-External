#include "Radar.h"

#include <cstdint>

#include "../../../cs/entity_list.h"
#include "../../../cs/game_globals.h"
#include "../../../cs/offsets/offsets.h"

namespace Radar {

void RevealEnemies(Memory& mem, std::uintptr_t client) {
    auto& s = g_Settings.radar;
    if (!s.enabled) return;
    if (offset::dwLocalPlayerPawn == 0 || offset::dwEntityList == 0) return;
    if (!offset::m_entitySpottedState || !offset::m_bSpotted) return;

    const uintptr_t localPawn = GameGlobals::GetLocalPawn(mem, client);
    if (!localPawn) return;

    const int localTeam = mem.Read<int>(localPawn + offset::m_iTeamNum);
    if (localTeam != 2 && localTeam != 3) return;

    const uintptr_t entityList = GameGlobals::GetEntityList(mem, client);
    if (!entityList) return;

    for (int i = 1; i < 65; ++i) {
        const uintptr_t controller = EntityList::GetEntity(mem, entityList, i);
        if (!controller) continue;

        const uintptr_t pawn = EntityList::GetPawnFromController(mem, entityList, controller);
        if (!pawn || pawn == localPawn) continue;

        const int hp = mem.Read<int>(pawn + offset::m_iHealth);
        if (hp <= 0) continue;

        const int team = mem.Read<int>(pawn + offset::m_iTeamNum);
        if (team != 2 && team != 3) continue;

        if (!s.showTeammates && team == localTeam) continue;
        if (!s.showEnemies && team != localTeam) continue;

        // Write spotted state so they appear on the in-game radar
        mem.Write<bool>(pawn + offset::m_entitySpottedState + offset::m_bSpotted, true);
    }
}

} // namespace Radar
