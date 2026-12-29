#include <vector>
#include <thread>
#include <algorithm>
#include <chrono>
#include <random>
#include "aimbot.h"
#include "../../cs/settings/CheckboxKeybinds.h"
#include "../../cs/vectors/vector.h"
#include "../../cs/offsets/offsets.h"
#include "../../cs/entity_list.h"
#include "../../cs/game_globals.h"
#include "../../cs/bone.hpp"
#include "../vischeck/vischeck_manager.h"

// ─────────────────────────────────────────────────────────────────────────────
// HELPERS COMPARTIDOS (usados también por SemiRage)
// ─────────────────────────────────────────────────────────────────────────────

void move_mouse(Vector22 position) {
    INPUT input = { 0 };
    input.type = INPUT_MOUSE;
    input.mi.dx = static_cast<LONG>(position.x);
    input.mi.dy = static_cast<LONG>(position.y);
    input.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &input, sizeof(INPUT));
}

void auto_fire() {
    INPUT input = { 0 };
    input.type = INPUT_MOUSE;
    input.mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    SendInput(1, &input, sizeof(INPUT));
    input.mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(1, &input, sizeof(INPUT));
}

// ─────────────────────────────────────────────────────────────────────────────
// PREDICCION DE MOVIMIENTO
// ─────────────────────────────────────────────────────────────────────────────

Vector3 PredictTargetPosition(Vector3 targetPos, Vector3 targetVelocity,
    Vector3 localPos, Memory&, uintptr_t, uintptr_t) {
    float dx = targetPos.x - localPos.x;
    float dy = targetPos.y - localPos.y;
    float dz = targetPos.z - localPos.z;
    float dist = sqrtf(dx * dx + dy * dy + dz * dz);
    return targetPos + (targetVelocity * (dist / 800.0f));
}

// ─────────────────────────────────────────────────────────────────────────────
// SELECCION DE HUESO
// ─────────────────────────────────────────────────────────────────────────────

Vector3 GetTargetBonePosition(Memory& mem, uintptr_t player_pawn,
    BoneSelection sel, view_matrix_t viewMatrix, const HitboxSelection& hitboxes) {
    uint64_t ba = EntityList::GetBoneArray(mem, player_pawn);
    float    cx = g_Settings.screen.width * 0.5f;
    float    cy = g_Settings.screen.height * 0.5f;

    switch (sel) {
    case BoneSelection::Body:
        return mem.Read<Vector3>(ba + bones::spine_mid * 32);

    case BoneSelection::Nearby: {
        Vector3 h = mem.Read<Vector3>(ba + bones::head * 32);
        Vector3 n = mem.Read<Vector3>(ba + bones::neck * 32);
        Vector3 s = mem.Read<Vector3>(ba + bones::spine_mid * 32);

        auto sd = [&](Vector3 p) -> float {
            Vector3 scr = p.WTS(viewMatrix);
            return scr.IsValid() ? sqrtf(powf(scr.x - cx, 2) + powf(scr.y - cy, 2)) : FLT_MAX;
            };
        float hd = sd(h), nd = sd(n), spd = sd(s);
        if (hd <= nd && hd <= spd && hd != FLT_MAX) return h;
        if (nd <= spd && nd != FLT_MAX)              return n;
        if (spd != FLT_MAX)                          return s;
        return h;
    }

    case BoneSelection::Smart: {
        struct BoneCandidate {
            int   id;
            float score;
        };

        const int BONE_IDS[] = { bones::head, bones::neck, bones::chest, bones::spine_mid };
        const int BONE_COUNT = 4;

        BoneCandidate best = { bones::head, -FLT_MAX };

        for (int i = 0; i < BONE_COUNT; i++) {
            Vector3 pos = mem.Read<Vector3>(ba + BONE_IDS[i] * 32);
            Vector3 scr = pos.WTS(viewMatrix);
            if (!scr.IsValid() || scr.z < 0.01f) continue;

            float distToCrosshair = sqrtf(powf(scr.x - cx, 2) + powf(scr.y - cy, 2));
            float depth = scr.z;

            float distScore = 1.0f / (1.0f + distToCrosshair * 0.01f);
            float depthScore = 1.0f / (1.0f + depth * 0.001f);
            float headBonus = (BONE_IDS[i] == bones::head) ? 1.5f : 1.0f;

            float score = (distScore * 0.4f + depthScore * 0.6f) * headBonus;

            if (score > best.score)
                best = { BONE_IDS[i], score };
        }

        return mem.Read<Vector3>(ba + best.id * 32);
    }

    case BoneSelection::MultiHitbox: {
        std::vector<int> candidateBones;
        candidateBones.reserve(10);
        if (hitboxes.head)    candidateBones.push_back(bones::head);
        if (hitboxes.neck)    candidateBones.push_back(bones::neck);
        if (hitboxes.chest)   candidateBones.push_back(bones::chest);
        if (hitboxes.stomach) candidateBones.push_back(bones::spine_mid);
        if (hitboxes.pelvis)  candidateBones.push_back(bones::pelvis);
        if (hitboxes.arms) {
            candidateBones.push_back(bones::left_arm);
            candidateBones.push_back(bones::right_arm);
        }
        if (hitboxes.legs) {
            candidateBones.push_back(bones::left_knee);
            candidateBones.push_back(bones::right_knee);
        }

        if (candidateBones.empty())
            return mem.Read<Vector3>(ba + bones::head * 32);

        float bestDist = FLT_MAX;
        Vector3 bestPos = mem.Read<Vector3>(ba + candidateBones[0] * 32);

        for (int boneId : candidateBones) {
            Vector3 pos = mem.Read<Vector3>(ba + boneId * 32);
            Vector3 scr = pos.WTS(viewMatrix);
            if (!scr.IsValid() || scr.z < 0.01f) continue;

            float d = sqrtf(powf(scr.x - cx, 2) + powf(scr.y - cy, 2));
            if (boneId == bones::head) d *= 0.90f;

            if (d < bestDist) {
                bestDist = d;
                bestPos = pos;
            }
        }
        return bestPos;
    }

    case BoneSelection::Head:
    default:
        return mem.Read<Vector3>(ba + bones::head * 32);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// NUEVA FUNCIÓN DE IDENTIFICACIÓN DE ARMA (SIN m_pClippingWeapon)
// ─────────────────────────────────────────────────────────────────────────────
uint16_t GetCurrentWeaponIndex(Memory& mem, std::uintptr_t client, uintptr_t localPawn) {
    // Solo usamos el método fiable: WeaponServices → ActiveWeapon → ResolveEntity → ItemDefinitionIndex
    if (!offset::m_pWeaponServices || !offset::m_hActiveWeapon || !offset::dwEntityList)
        return 0;

    uintptr_t weaponServices = mem.Read<uintptr_t>(localPawn + offset::m_pWeaponServices);
    if (!weaponServices) return 0;

    uint32_t activeWeaponHandle = mem.Read<uint32_t>(weaponServices + offset::m_hActiveWeapon);
    if (!activeWeaponHandle || activeWeaponHandle == 0xFFFFFFFF) return 0;

    uintptr_t entity_list = GameGlobals::GetEntityList(mem, client);
    if (!entity_list) return 0;

    // Resolver la entidad del arma activa
    uintptr_t activeWeapon = EntityList::GetEntityFromHandle(mem, entity_list, activeWeaponHandle);
    if (!activeWeapon) return 0;

    // Leer el índice de definición del arma
    if (!offset::m_AttributeManager || !offset::m_Item || !offset::m_iItemDefinitionIndex)
        return 0;

    return mem.Read<uint16_t>(activeWeapon + offset::m_AttributeManager + offset::m_Item + offset::m_iItemDefinitionIndex);
}

// ─────────────────────────────────────────────────────────────────────────────
// Devuelve el puntero a la entidad del arma activa (para leer flags del arma)
// ─────────────────────────────────────────────────────────────────────────────
uintptr_t GetActiveWeaponEntity(Memory& mem, std::uintptr_t client, uintptr_t localPawn) {
    if (!offset::m_pWeaponServices || !offset::m_hActiveWeapon || !offset::dwEntityList)
        return 0;

    uintptr_t weaponServices = mem.Read<uintptr_t>(localPawn + offset::m_pWeaponServices);
    if (!weaponServices) return 0;

    uint32_t activeWeaponHandle = mem.Read<uint32_t>(weaponServices + offset::m_hActiveWeapon);
    if (!activeWeaponHandle || activeWeaponHandle == 0xFFFFFFFF) return 0;

    uintptr_t entity_list = GameGlobals::GetEntityList(mem, client);
    if (!entity_list) return 0;

    return EntityList::GetEntityFromHandle(mem, entity_list, activeWeaponHandle);
}

// ─────────────────────────────────────────────────────────────────────────────
// AIMBOT PRINCIPAL
// ─────────────────────────────────────────────────────────────────────────────

void HandleAimbot(Memory& mem, std::uintptr_t client) {
    Vector22 SCREEN_CENTER = { g_Settings.screen.width * 0.5f, g_Settings.screen.height * 0.5f };

    while (true) {
        // Yield to semi-rage if active
        if (IsCheckboxFeatureActive("Semi-Rage")) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }
        if (!IsCheckboxFeatureActive("Aimbot")) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        // ── Local player ──────────────────────────────────────────────────────
        uintptr_t localAddr = GameGlobals::GetLocalPawn(mem, client);
        if (!localAddr) { std::this_thread::sleep_for(std::chrono::milliseconds(10)); continue; }
        if (mem.Read<int>(localAddr + offset::m_iHealth) <= 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50)); continue;
        }

        // ── Globals shortcut & per-weapon config ─────────────────────────────
        auto& ab = g_Settings.aimbot;

        uint16_t currentWeaponId = GetCurrentWeaponIndex(mem, client, localAddr);
        float currentFov = ab.GetEffectiveFov(currentWeaponId);
        float currentSmooth = ab.GetEffectiveSmooth(currentWeaponId);
        bool usePrediction = ab.GetEffectivePrediction(currentWeaponId);
        bool useAutoFire = ab.GetEffectiveAutoFire(currentWeaponId);
        bool useMicroJitter = ab.GetEffectiveMicroJitter(currentWeaponId);
        float microJitterIntensity = ab.GetEffectiveMicroJitterIntensity(currentWeaponId);
        HitboxSelection effectiveHitboxes = ab.GetEffectiveHitboxes(currentWeaponId);
        BoneSelection   effectiveBoneSel  = ab.GetEffectiveBoneSelector(currentWeaponId);

        uintptr_t     entity_list = GameGlobals::GetEntityList(mem, client);
        int           localTeam = mem.Read<int>(localAddr + offset::m_iTeamNum);
        view_matrix_t viewMatrix = GameGlobals::GetViewMatrix(mem, client);

        float     bestDist = FLT_MAX;
        Vector22  bestPoint = {};
        uintptr_t bestPawn = 0;
        Vector3   bestBonePos = {};

        // Auto-wall fallback: targets only reachable through penetrable
        // surfaces (hulls mesh) — always lower priority than visible ones.
        float     bestPenDist = FLT_MAX;
        Vector22  bestPenPoint = {};
        uintptr_t bestPenPawn = 0;
        Vector3   bestPenBonePos = {};
        const bool autoWall = g_Settings.aimbot.autoWall;
        const float minWallbangDmg = g_Settings.aimbot.minWallbangDamage;

        // ── Entity scan ───────────────────────────────────────────────────────
        for (int i = 1; i <= 64; i++) {
            uintptr_t ctrl = EntityList::GetEntity(mem, entity_list, i);
            if (!ctrl) continue;
            uintptr_t pawn = EntityList::GetPawnFromController(mem, entity_list, ctrl);
            if (!pawn || pawn == localAddr) continue;

            if (mem.Read<int>(pawn + offset::m_iTeamNum) == localTeam) continue;
            if (mem.Read<int>(pawn + offset::m_iHealth) <= 0)                      continue;

            Vector3 bone = GetTargetBonePosition(mem, pawn, effectiveBoneSel, viewMatrix, effectiveHitboxes);
            Vector3 finalPos = bone;
            bool penetrable = false;

            if (ab.GetEffectiveVisCheck(currentWeaponId)) {
                if (VisCheck_HasMap()) {
                    Vector3 lorigin = mem.Read<Vector3>(localAddr + offset::m_vOldOrigin);
                    Vector3 localEye = lorigin + (offset::m_vecViewOffset ? mem.Read<Vector3>(localAddr + offset::m_vecViewOffset) : Vector3(0.0f, 0.0f, 64.0f));
                    if (!VisCheck_IsVisible(localEye, bone)) {
                        // Not directly visible: with Auto wall on, check if the
                        // ray only crosses penetrable prop hulls and does
                        // enough estimated damage to be worth the shot.
                        if (!autoWall) continue;
                        // canAutoWall = positive estimated damage through
                        // penetrable geo only (0.0f = not wallbangable).
                        vischeck::VisPenetrationInfo pinfo;
                        const float penDmg = VisCheck_EstimateHitDamage(currentWeaponId, localEye, bone, &pinfo);
                        if (penDmg <= 0.0f || penDmg < minWallbangDmg) continue;
                        penetrable = true;
                    }
                } else {
                    if (!mem.Read<bool>(pawn + offset::m_entitySpottedState + offset::m_bSpotted))
                        continue;
                }
            }

            if (usePrediction) {
                Vector3 vel = mem.Read<Vector3>(pawn + offset::m_vecVelocity);
                Vector3 lpos = mem.Read<Vector3>(localAddr + offset::m_vOldOrigin);
                static Vector3 lastVel = {};
                float vlen = sqrtf(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z);
                if (vlen > 0) { vel = (vel + lastVel) * 0.5f; lastVel = vel; }
                vel.x *= 0.07f; vel.y *= 0.07f; vel.z *= 0.07f;
                finalPos = PredictTargetPosition(bone, vel, lpos, mem, localAddr, pawn);
            }

            Vector3 scr = finalPos.WTS(viewMatrix);
            if (!scr.IsValid() || scr.z < 0.01f) continue;

            float d = sqrtf(powf(scr.x - SCREEN_CENTER.x, 2) + powf(scr.y - SCREEN_CENTER.y, 2));
            if (penetrable) {
                if (d < bestPenDist && d < currentFov) {
                    bestPenDist = d; bestPenPoint = { scr.x, scr.y }; bestPenPawn = pawn;
                    bestPenBonePos = bone;
                }
            } else if (d < bestDist && d < currentFov) {
                bestDist = d; bestPoint = { scr.x, scr.y }; bestPawn = pawn;
                bestBonePos = bone;
            }
        }

        // No visible target: fall back to the closest wallbang candidate.
        bool bestIsPenetrable = false;
        if (!bestPawn && bestPenPawn) {
            bestPawn = bestPenPawn;
            bestPoint = bestPenPoint;
            bestBonePos = bestPenBonePos;
            bestIsPenetrable = true;
        }

        if (!bestPawn) { std::this_thread::sleep_for(std::chrono::milliseconds(4)); continue; }

        float sf = 1.0f / currentSmooth;

        float aimX = (bestPoint.x - SCREEN_CENTER.x) * sf;
        float aimY = (bestPoint.y - SCREEN_CENTER.y) * sf;

        if (useMicroJitter) {
            static thread_local std::mt19937 rng(std::random_device{}());
            std::uniform_real_distribution<float> dist(-microJitterIntensity, microJitterIntensity);
            aimX += dist(rng);
            aimY += dist(rng);
        }

        move_mouse({ aimX, aimY });

        // ── Auto fire (con delays de triggerbot por arma si aplica) ────
        // Fire gate: isVisible || (autoWall && canAutoWall) on the selected
        // target — independent of whether Visible Check filtered tracking.
        if (useAutoFire) {
            bool canFire = false;
            bool firePenetrable = bestIsPenetrable;
            if (bestIsPenetrable) {
                // autoWall + canAutoWall already verified during the scan.
                canFire = true;
            } else if (VisCheck_HasMap()) {
                Vector3 lorigin = mem.Read<Vector3>(localAddr + offset::m_vOldOrigin);
                Vector3 localEye = lorigin + (offset::m_vecViewOffset
                    ? mem.Read<Vector3>(localAddr + offset::m_vecViewOffset)
                    : Vector3(0.0f, 0.0f, 64.0f));
                if (VisCheck_IsVisible(localEye, bestBonePos)) {
                    canFire = true;
                } else if (autoWall) {
                    const float penDmg = VisCheck_EstimateHitDamage(currentWeaponId,
                        localEye, bestBonePos, nullptr);
                    if (penDmg > 0.0f && penDmg >= minWallbangDmg) {
                        canFire = true;
                        firePenetrable = true;
                    }
                }
            } else {
                canFire = mem.Read<bool>(bestPawn + offset::m_entitySpottedState + offset::m_bSpotted);
            }

            bool onTarget = false;
            int ci = mem.Read<int>(localAddr + offset::m_iIDEntIndex);
            if (ci >= 0) {
                uintptr_t ent = EntityList::GetEntity(mem, entity_list, ci);
                onTarget = (ent == bestPawn);
            }
            // Penetrable shots never show up in m_iIDEntIndex — the game's
            // crosshair trace stops at the penetrable surface. Fire when the
            // smoothed aim is close enough to the target point instead.
            if (!onTarget && firePenetrable) {
                float dx = bestPoint.x - SCREEN_CENTER.x;
                float dy = bestPoint.y - SCREEN_CENTER.y;
                onTarget = (dx * dx + dy * dy) < 25.0f; // ~5px
            }
            if (canFire && onTarget) {
                float delayBefore = g_Settings.triggerbot.delayBefore;
                float delayAfter = g_Settings.triggerbot.delayAfter;
                auto trigIt = g_Settings.triggerbot.weaponConfigs.find(currentWeaponId);
                if (trigIt != g_Settings.triggerbot.weaponConfigs.end() &&
                    trigIt->second.enabled && trigIt->second.customDelay) {
                    delayBefore = trigIt->second.delayBefore;
                    delayAfter = trigIt->second.delayAfter;
                }

                std::this_thread::sleep_for(std::chrono::duration<float, std::milli>(delayBefore));
                auto_fire();
                std::this_thread::sleep_for(std::chrono::duration<float, std::milli>(delayAfter));
            }
        }

        // ── Descanso del bucle (SIEMPRE) ─────────────────────────────────────
        // 4ms (~250Hz): still instant for aim, halves the RPM scan rate.
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
}