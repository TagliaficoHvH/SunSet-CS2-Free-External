#include "Radar.h"

#include <cstdint>

#include "../../../cs/offsets/offsets.h"

namespace Radar {

void RevealEnemies(Memory& mem, std::uintptr_t client) {
    auto& s = g_Settings.radar;
    if (!s.enabled) return;
    if (offset::dwLocalPlayerPawn == 0 || offset::dwEntityList == 0) return;
    if (!offset::m_entitySpottedState || !offset::m_bSpotted) return;

    const uintptr_t localPawn = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
    if (!localPawn) return;

    const int localTeam = mem.Read<int>(localPawn + offset::m_iTeamNum);
    if (localTeam != 2 && localTeam != 3) return;

    const uintptr_t entityList = mem.Read<uintptr_t>(client + offset::dwEntityList);
    if (!entityList) return;

    for (int i = 1; i < 65; ++i) {
        const uintptr_t listEntry = mem.Read<uintptr_t>(entityList + (8LL * (i & 0x7FFF) >> 9) + 16);
        if (!listEntry) continue;

        const uintptr_t controller = mem.Read<uintptr_t>(listEntry + 0x70 * (i & 0x1FF));
        if (!controller) continue;

        const uint32_t hPawn = mem.Read<uint32_t>(controller + offset::m_hPlayerPawn);
        if (!hPawn) continue;

        const uintptr_t pawnListEntry = mem.Read<uintptr_t>(entityList + 0x8 * ((hPawn & 0x7FF) >> 9) + 16);
        if (!pawnListEntry) continue;

        const uintptr_t pawn = mem.Read<uintptr_t>(pawnListEntry + 0x70 * (hPawn & 0x1FF));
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
