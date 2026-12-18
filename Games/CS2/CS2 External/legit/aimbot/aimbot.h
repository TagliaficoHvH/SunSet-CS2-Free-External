#pragma once
#include <Windows.h>
#include "../../cs/memory/memory.h"
#include "../../cs/settings/Settings.h"
#include "../../cs/vectors/vector.h"
#include "../../cs/render/render.h"
#include "../../cs/weapon_index.h"

// Shared helpers (also used by SemiRage)
void    move_mouse(Vector22 position);
void    auto_fire();

// Aimbot core
Vector3 PredictTargetPosition(Vector3 targetPos, Vector3 targetVelocity, Vector3 localPos,
    Memory& mem, uintptr_t localPlayerAddr, uintptr_t player_pawn);
Vector3 GetTargetBonePosition(Memory& mem, uintptr_t player_pawn,
    BoneSelection boneSelection, view_matrix_t viewMatrix, const HitboxSelection& hitboxes);
uint16_t GetCurrentWeaponIndex(Memory& mem, std::uintptr_t client, uintptr_t localPawn);
uintptr_t GetActiveWeaponEntity(Memory& mem, std::uintptr_t client, uintptr_t localPawn);
void    HandleAimbot(Memory& mem, std::uintptr_t client);

