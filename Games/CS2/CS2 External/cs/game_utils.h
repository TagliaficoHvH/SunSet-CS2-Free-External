#pragma once

#include <cstdint>
#include "memory/memory.h"
#include "offsets/offsets.h"
#include "game_globals.h"

// Shared game-state helpers.
namespace GameUtils {

    inline uintptr_t GetLocalPlayerPawn(Memory& mem, uintptr_t client)
    {
        return GameGlobals::GetLocalPawn(mem, client);
    }

    // True when the local player is on a playing team (T or CT).
    // Does not require being alive (still true while dead/spectating).
    inline bool IsLocalPlayerOnATeam(Memory& mem, uintptr_t client)
    {
        uintptr_t localPawn = GetLocalPlayerPawn(mem, client);
        if (!localPawn) return false;

        int team = mem.Read<int>(localPawn + offset::m_iTeamNum);
        return (team == 2 || team == 3);
    }

    // True when the local player is spawned in a match (T or CT, alive).
    inline bool IsLocalPlayerInGame(Memory& mem, uintptr_t client)
    {
        uintptr_t localPawn = GetLocalPlayerPawn(mem, client);
        if (!localPawn) return false;

        int team = mem.Read<int>(localPawn + offset::m_iTeamNum);
        int health = mem.Read<int>(localPawn + offset::m_iHealth);
        return (team == 2 || team == 3) && health > 0;
    }
}
