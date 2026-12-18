#pragma once

#include <cstdint>
#include "../../../cs/memory/memory.h"
#include "../../../cs/settings/Settings.h"
#include "../../../cs/offsets/offsets.h"
#include "../../../cs/vectors/vector.h"

struct CAimPunchVector {
    std::uint32_t count;
    std::uintptr_t data;
};

namespace RCS {
    void RecoilControl(Memory& mem, std::uintptr_t client, uintptr_t localPlayer);
    void UpdateAngles(Memory& mem, uintptr_t localPlayer, Vector22& angles);
}

void HandleRCS(Memory& mem, std::uintptr_t client);