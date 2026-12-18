#pragma once

#include "../../../cs/memory/memory.h"
#include "../../../cs/settings/Settings.h"

namespace Radar {
    // Reveal enemies (and optionally teammates) on the in-game radar
    // by writing to m_bSpotted on each player pawn.
    void RevealEnemies(Memory& mem, std::uintptr_t client);
}
