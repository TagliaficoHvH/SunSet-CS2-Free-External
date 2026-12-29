#pragma once

#include <cstdint>
#include "memory/memory.h"
#include "offsets/offsets.h"
#include "vectors/vector.h"

// Shared helpers for walking the Source 2 entity list.
// Entity handles encode: index = handle & 0x7FFF, page = index >> 9, slot = index & 0x1FF.
//
// GetEntity resolves through a cached snapshot of the whole entity table:
// the page table is read in a single RPM and each 512-slot page is bulk-read
// (57KB) once per ~12ms, so repeated lookups cost zero ReadProcessMemory
// calls instead of two per entity.
//
// The rest of this module caches the per-entity values every feature used to
// re-read on every call: pawn handles (~200ms), the local controller slot
// (~500ms), team/health (~100ms) and the bone-array pointer (~100ms).
namespace EntityList {

    // Returns the raw entity pointer at a given entity-list index.
    uintptr_t GetEntity(Memory& mem, uintptr_t entityList, int index);

    // Resolves an entity handle (e.g. m_hActiveWeapon) to an entity pointer.
    inline uintptr_t GetEntityFromHandle(Memory& mem, uintptr_t entityList, uint32_t handle)
    {
        if (!entityList || handle == 0 || handle == 0xFFFFFFFF) return 0;
        return GetEntity(mem, entityList, static_cast<int>(handle & 0x7FFF));
    }

    // Convenience: controller at player slot -> its pawn.
    // The m_hPlayerPawn handle is cached ~200ms per controller: it only changes
    // on respawn/team switch, and stale hits are filtered by health checks.
    uintptr_t GetPawnFromController(Memory& mem, uintptr_t entityList, uintptr_t controller);

    // Result of the local-controller scan used by the spotted-mask fallback
    // (no vischeck map loaded). index = slot in the entity list (-1 = unknown),
    // pawnIndex = local pawn handle & 0x7FFF.
    struct LocalControllerInfo {
        int index = -1;
        uint32_t pawnIndex = 0;
    };

    // Scans slots 0..63 for the local controller (matching dwLocalPlayerController
    // or m_bIsLocalPlayerController). Cached ~500ms — the slot is stable per
    // session and only changes on reconnect/map change.
    LocalControllerInfo FindLocalController(Memory& mem, uintptr_t entityList, uintptr_t localController);

    // Team number / health reads cached ~100ms, keyed by entity address.
    // Used by ESP/chams where a few ms of staleness is invisible; combat
    // features keep reading fresh values directly.
    int ReadTeamNum(Memory& mem, uintptr_t entity);
    int ReadHealth(Memory& mem, uintptr_t pawn);

    // Bone array pointer for a pawn (m_pGameSceneNode -> m_modelState+0x80),
    // cached ~100ms. Bone *positions* are always read fresh afterwards.
    uintptr_t GetBoneArray(Memory& mem, uintptr_t pawn);

    // Bulk-reads bone positions [0, boneCount) with a single RPM.
    // outPositions must hold at least boneCount Vector3s. Each bone slot is
    // 32 bytes with the position Vector3 at offset 0.
    bool ReadBonePositions(Memory& mem, uintptr_t boneArray, int boneCount, Vector3* outPositions);
}
