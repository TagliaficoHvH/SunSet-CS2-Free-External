#pragma once

#include <cstdint>
#include "memory/memory.h"
#include "vectors/view_matrix.hpp"

// Cached reads of client.dll globals shared by every feature thread.
// Each direct mem.Read<T>(client + dwX) is a ReadProcessMemory syscall, and
// the hot loops (aimbot/SemiRage ~250Hz, ESP/chams per frame) were issuing
// thousands of them per second for values that almost never change.
//
// Two TTL tiers:
//   - view matrix: ~3ms (it changes every rendered frame; sub-frame stale)
//   - static pointers (local pawn, entity list, local controller, global
//     vars): ~50ms (they only change on spawn/death/map switch)
// All getters share one refresh, so the whole process costs ~5 RPM per TTL
// window regardless of how many features ask.
namespace GameGlobals {

    view_matrix_t GetViewMatrix(Memory& mem, uintptr_t client);
    uintptr_t GetLocalPawn(Memory& mem, uintptr_t client);
    uintptr_t GetEntityList(Memory& mem, uintptr_t client);
    uintptr_t GetLocalController(Memory& mem, uintptr_t client);
    uintptr_t GetGlobalVars(Memory& mem, uintptr_t client);
}
