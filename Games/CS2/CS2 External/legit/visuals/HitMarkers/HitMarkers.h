#pragma once

#include "../../../cs/memory/memory.h"
#include "../../../cs/settings/Settings.h"

namespace HitMarkers {
    // Background thread that polls enemy health deltas to detect hits/kills
    // and queues marker + damage-number events to be drawn.
    void HandleHitDetector(Memory& mem, std::uintptr_t client);

    // Drawn from the main render loop (must run on main thread for ImGui).
    void Render(Memory& mem, std::uintptr_t client);
}
