#pragma once
#include <vector>
#include <mutex>
#include "../../../cs/memory/memory.h"
#include "../../../cs/vectors/vector.h"

void UpdateGrenadePrediction(Memory& mem, std::uintptr_t client);
void RenderGrenadePrediction(Memory& mem, std::uintptr_t client);

enum GrenadeType {
    GRENADE_NONE = 0,
    GRENADE_FLASH = 43,
    GRENADE_HE = 44,
    GRENADE_SMOKE = 45,
    GRENADE_MOLOTOV = 46,
    GRENADE_DECOY = 47,
    GRENADE_INC = 48
};

struct GrenadeInfo {
    std::vector<Vector3> path;
    bool active = false;
    GrenadeType type = GRENADE_NONE;
    std::mutex mtx;
};
