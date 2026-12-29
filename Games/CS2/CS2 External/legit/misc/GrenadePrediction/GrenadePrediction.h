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
    // Indices into `path` where a real bounce occurred.
    std::vector<int> bounceIndices;
    // Predicted detonation point (timed fuse nades) or ignition point
    // (molotov/inc fire on first surface contact). hasDetonation = false
    // when no marker applies.
    Vector3 detonationPos{};
    float detonationTime = 0.0f; // seconds after release
    bool hasDetonation = false;
    // true when the marker is a fire ignition (molotov/inc on walkable
    // surface); false for timed-fuse boom or air-burst dud.
    bool detonationIsIgnite = false;
    bool active = false;
    GrenadeType type = GRENADE_NONE;

    // Live diagnostics (temporary): raw inputs + sim summary for on-screen debug.
    float dbgStrength = 0.0f;
    float dbgSpeed = 0.0f;
    Vector3 dbgSpawn{};
    Vector3 dbgAngles{};
    Vector3 dbgApex{};
    Vector3 dbgFirstBounce{};
    bool dbgHasBounce = false;
    bool dbgMap = false;
    int dbgPathSize = 0;
    int dbgMesh = -1;
    std::mutex mtx;
};
