#pragma once

// Shared grenade ballistic simulation used by the local grenade prediction
// and the enemy nade trajectory in Grenade Timers.
//
// Constants verified against the CS2 server binary + recorded demos
// (memorin.app mechanics reference):
//   - gravity 320 u/s^2 (0.4 * sv_gravity), zero air drag, all nade types
//   - integrator: two 1/128 s substeps per 64 Hz tick, gravity -2.5 u/s each,
//     z advances by the average of pre/post-gravity velocity
//   - bounce: v+ = 0.45 * reflect(v-, n) on EVERY surface (both components)
//   - rest: a collision on a ground-facing normal (n.z > 0.1) whose
//     post-bounce speed is < 20 u/s zeroes the velocity (comes to rest)

#include <vector>
#include <string>
#include <cmath>
#include <algorithm>

#include "../../../cs/vectors/vector.h"
#include "../../vischeck/vischeck_manager.h"

namespace grenadesim {

    enum class Type {
        NONE = 0,
        FLASH = 43,
        HE = 44,
        SMOKE = 45,
        MOLOTOV = 46,
        DECOY = 47,
        INC = 48
    };

    inline constexpr float CS_TICK_INTERVAL = 1.0f / 64.0f;
    inline constexpr float SUBSTEP_INTERVAL = 1.0f / 128.0f;
    inline constexpr float GRAVITY = 320.0f;
    inline constexpr float RESTITUTION = 0.45f;
    inline constexpr float REST_SPEED = 20.0f;
    inline constexpr float REST_NORMAL_Z = 0.1f;
    inline constexpr float MAX_SIM_TIME = 3.0f;
    inline constexpr float FUSE_HE_FLASH_DECOY = 1.5f;
    // Molotov/incendiary air-burst if they never reach a walkable surface.
    inline constexpr float FIRE_AIR_FUSE = 2.0f;

    // Timed-fuse nades detonate mid-air; fire nades ignite on walkable
    // surfaces; smoke emits once it comes to rest.
    inline bool IsTimedFuse(Type type)
    {
        return type == Type::HE || type == Type::FLASH || type == Type::DECOY;
    }

    inline bool IsFire(Type type)
    {
        return type == Type::MOLOTOV || type == Type::INC;
    }

    inline Type FromWeaponIndex(uint16_t weaponId)
    {
        switch (weaponId) {
        case 43: return Type::FLASH;
        case 44: return Type::HE;
        case 45: return Type::SMOKE;
        case 46: return Type::MOLOTOV;
        case 47: return Type::DECOY;
        case 48: return Type::INC;
        default: return Type::NONE;
        }
    }

    struct SimResult {
        std::vector<Vector3> path;
        std::vector<int> bounceIndices;
        Vector3 detonationPos{};
        float detonationTime = 0.0f;
        bool hasDetonation = false;
        bool detonationIsIgnite = false;
        bool cameToRest = false;
        // Index of the .opt mesh that produced the FIRST collision
        // (-1 = none / fallback plane). Used to diagnose false hits on
        // clip/skybox geometry that projectiles pass through.
        int firstCollisionMesh = -1;
    };

    inline Vector3 ReflectVelocity(const Vector3& vel, const Vector3& normal,
                                   float restitution)
    {
        // Specular reflection, then uniform scale: v+ = e * reflect(v-, n).
        float dot = vel.x * normal.x + vel.y * normal.y + vel.z * normal.z;
        return (vel - normal * (2.0f * dot)) * restitution;
    }

    inline float VecLen(const Vector3& v)
    {
        return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    }

    // .opt mesh indices that hold clip/skybox volume geometry: projectiles
    // pass through them in game even though the raycast sees them as solid.
    // Within masked meshes only triangles longer than CLIP_TRI_EDGE are
    // ignored — the huge box faces — while small prop triangles still
    // collide, so crates/windows keep blocking like they do in game.
    // Verified per map via offline .opt analysis + on-screen bm= diagnostics.
    inline constexpr float CLIP_TRI_EDGE = 1200.0f;

    // skipMeshMask bit layout (see vischeck.h):
    //   bit i      => skip mesh i entirely (pure clip/skybox shell)
    //   bit 32 + i => edge-filter mesh i: ignore only tris longer than
    //                 ProjectileClipEdgeForMap() (mixed mesh: clip faces + props)
    // Mesh indices verified per map via offline .opt analysis.
    inline unsigned long long ProjectileSkipMaskForMap(const std::string& map)
    {
        if (map == "mirage" || map == "de_mirage") return (1ull << 2) | (1ull << 7);
        // m5 = skybox shell; m1 = clip volumes + duplicated world geo
        // (invisible boxes ~384-608u edge that nades pass through). Real
        // collision survives via m0/m2/m3/m4/m6 — full skip both.
        if (map == "dust2" || map == "de_dust2") return (1ull << 5) | (1ull << 1);
        // m4 = "collisions" layer (clip mixed with duplicated geo, 13% unique);
        // m8 = skybox shell.
        if (map == "inferno" || map == "de_inferno") return (1ull << 4) | (1ull << 8);
        // m1 = "collisions" layer (9% unique tris — clip boxes + dupes).
        // m9/m10 were REMOVED: they hold unique real geometry (doors) that
        // projectiles must still hit.
        if (map == "nuke" || map == "de_nuke") return (1ull << 1);
        // m7 = "collisions+walls" layer (24% unique); m8 = skybox shell.
        if (map == "anubis" || map == "de_anubis") return (1ull << 7) | (1ull << 8);
        // m3 = "collisions" layer (11% unique); m10 = skybox shell.
        if (map == "cache" || map == "de_cache") return (1ull << 3) | (1ull << 10);
        // m0 = coarse collision/clip shell (invisible clip volumes + thick
        // proxy tris). Real collision lives in the detail meshes m1-m9, so
        // the whole mesh is skipped for projectiles — verified in game:
        // bm=1 reports the actual walls, bm=0 only false clip hits.
        if (map == "ancient" || map == "de_ancient") return (1ull << 0);
        return 0ull;
    }

    // Longest-edge threshold for edge-filtered meshes (bit 32+i). Verified:
    // ancient m0 has exactly 12 tris >1200u and all are map-border clip faces;
    // dust2 m1's clip tris are 1272-3316u while real props stay well under.
    inline float ProjectileClipEdgeForMap(const std::string& map)
    {
        (void)map;
        return CLIP_TRI_EDGE;
    }

    // .opt mesh index holding bullet-penetrable prop collision hulls
    // ("hulls" = the LAST mesh on maps where prop hulls are separated from
    // world geometry). Verified via bm= diagnostics — see maps/MESH_NOTES.md.
    //
    // Only maps where penetrable surfaces live EXCLUSIVELY in the hulls mesh
    // get a mask: inferno bm0 and nuke bm0/bm11 mix solid world geo with
    // penetrable surfaces, so no per-mesh mask is possible there.
    //
    // A mesh may appear in BOTH this mask and ProjectileSkipMaskForMap
    // (mirage bm2 = clip layer that also holds penetrable props): the
    // penetration trace un-skips penMask meshes so their hits register.
    inline unsigned long long PenetrableMeshMaskForMap(const std::string& map)
    {
        // mirage: m8 = hulls; m2 = clip/limits layer that also holds
        // penetrable props (shoot-through like clip anyway); m5 = palace
        // wood/props layer with penetrable surfaces. None overlap the
        // solid-wall bm, so whole-mesh penetrable is safe here.
        if (map == "mirage" || map == "de_mirage") return (1ull << 8) | (1ull << 2) | (1ull << 5);
        if (map == "dust2" || map == "de_dust2") return (1ull << 6);
        if (map == "anubis" || map == "de_anubis") return (1ull << 9);
        // cache: m11 = hulls; m2/m5 flagged as possible penetrable objects
        // (unconfirmed, same bm numbers as mirage). bm2/bm5 are NOT in the
        // projectile skipMask so no un-skip needed. Revert if false wallbangs.
        if (map == "cache" || map == "de_cache") return (1ull << 11) | (1ull << 2) | (1ull << 5);
        if (map == "ancient" || map == "de_ancient") return (1ull << 9);
        return 0ull;
    }

    // Simulates the grenade trajectory with the game's own flight law.
    // When a vischeck map is loaded it uses real map collision (raycast per
    // tick with surface normals); otherwise it falls back to a flat ground
    // plane at the player's feet. skipMeshes ignores whole .opt meshes.
    // fuseTimeOverride: for enemy projectiles already in flight — the fuse
    // remaining until detonation instead of the full throw fuse, so the
    // predicted path stops where the nade will actually explode.
    inline SimResult Simulate(const Vector3& startPos, const Vector3& throwVel,
                              Type type, bool useMap, float fallbackGroundZ,
                              unsigned long long skipMeshes = 0ull,
                              float clipEdgeMin = CLIP_TRI_EDGE,
                              float fuseTimeOverride = -1.0f)
    {
        SimResult res;
        const bool timed = IsTimedFuse(type);
        const bool fire = IsFire(type);
        const float fuse = (fuseTimeOverride > 0.0f)
            ? fuseTimeOverride
            : (timed ? FUSE_HE_FLASH_DECOY : FIRE_AIR_FUSE);
        const float simLimit = timed ? fuse : MAX_SIM_TIME;

        Vector3 pos = startPos;
        Vector3 vel = throwVel;
        const float dt = CS_TICK_INTERVAL;
        int maxSteps = static_cast<int>(simLimit / dt) + 1;

        res.path.reserve(maxSteps);
        res.path.push_back(pos);

        float elapsed = 0.0f;
        int bounceCount = 0;

        for (int step = 0; step < maxSteps && bounceCount < 15; step++) {
            Vector3 prevPos = pos;
            float prevElapsed = elapsed;

            // Two 1/128 s substeps per tick: gravity subtracts GRAVITY*SUBSTEP
            // (2.5 u/s) each, and z advances by the average of the pre- and
            // post-gravity velocity — the exact order the server uses.
            for (int s = 0; s < 2; ++s) {
                float vz0 = vel.z;
                vel.z -= GRAVITY * SUBSTEP_INTERVAL;
                pos.x += vel.x * SUBSTEP_INTERVAL;
                pos.y += vel.y * SUBSTEP_INTERVAL;
                pos.z += ((vz0 + vel.z) * 0.5f) * SUBSTEP_INTERVAL;
            }
            Vector3 nextPos = pos;

            Vector3 travel = nextPos - prevPos;
            float segLen = VecLen(travel);
            elapsed += dt;

            bool collided = false;
            Vector3 hitPos = nextPos;
            Vector3 hitNormal(0.0f, 0.0f, 1.0f);

            if (useMap && segLen > 1e-4f) {
                // Real map collision: raycast the movement segment.
                Vector3 dir = travel / segLen;
                float hitDist = 0.0f;
                Vector3 normal;
                int hitMeshIdx = -1;
                if (VisCheck_Raycast(prevPos, dir, segLen + 0.5f, hitDist, &normal, &hitMeshIdx, skipMeshes, clipEdgeMin) &&
                    hitDist > 0.1f && hitDist < segLen) {
                    hitPos = prevPos + (dir * hitDist);
                    hitNormal = normal.IsValid() ? normal : Vector3(0.0f, 0.0f, 1.0f);
                    collided = true;
                    if (res.bounceIndices.empty())
                        res.firstCollisionMesh = hitMeshIdx;
                }
            }
            else {
                // Fallback: flat ground plane + coarse segment checks.
                constexpr int INTERP_STEPS = 10;
                for (int i = 1; i <= INTERP_STEPS; i++) {
                    float t = static_cast<float>(i) / INTERP_STEPS;
                    Vector3 interp = prevPos + (nextPos - prevPos) * t;
                    if (interp.z <= fallbackGroundZ) {
                        hitPos = interp;
                        hitNormal = Vector3(0.0f, 0.0f, 1.0f);
                        collided = true;
                        break;
                    }
                }
            }

            if (collided) {
                res.path.push_back(hitPos);
                res.bounceIndices.push_back(static_cast<int>(res.path.size()) - 1);
                bounceCount++;

                // Fire grenades only ignite on walkable surfaces (~30 deg
                // from horizontal => normal.z >= ~0.85). Walls and steep
                // surfaces just bounce, like in game.
                if (fire && hitNormal.z >= 0.85f) {
                    res.detonationPos = hitPos;
                    res.detonationTime = elapsed;
                    res.detonationIsIgnite = true;
                    res.hasDetonation = true;
                    break;
                }

                vel = ReflectVelocity(vel, hitNormal, RESTITUTION);

                // Rest transition: a collision on a ground-facing normal
                // whose post-bounce speed is under 20 u/s stops the nade.
                // Walls never rest (their normal fails the z gate).
                if (hitNormal.z > REST_NORMAL_Z && VecLen(vel) < REST_SPEED) {
                    res.cameToRest = true;
                    res.path.push_back(hitPos);
                    break;
                }

                // Push off the surface along its normal so the next raycast
                // doesn't immediately re-hit the same triangle.
                pos = hitPos + (hitNormal * 1.0f);
            }
            else {
                pos = nextPos;
                res.path.push_back(pos);
            }

            // Timed fuse: interpolate the exact detonation point.
            if (timed && !res.hasDetonation && elapsed >= fuse) {
                float alpha = (fuse - prevElapsed) / dt;
                if (alpha < 0.0f) alpha = 0.0f;
                if (alpha > 1.0f) alpha = 1.0f;
                res.detonationPos = prevPos + ((pos - prevPos) * alpha);
                res.detonationTime = fuse;
                res.hasDetonation = true;
                res.path.push_back(res.detonationPos);
                break;
            }

            // Molotov/inc air-burst if they never reach a walkable surface.
            if (fire && !res.hasDetonation && elapsed >= fuse) {
                res.detonationPos = pos;
                res.detonationTime = elapsed;
                res.hasDetonation = true;
                break;
            }
        }

        // Smoke: detonation = rest position (end of path).
        if (!timed && !fire && !res.hasDetonation && !res.path.empty()) {
            res.detonationPos = res.path.back();
            res.detonationTime = elapsed;
            res.hasDetonation = true;
        }
        // Fire grenades that never ignited: mark path end as a dud.
        if (fire && !res.hasDetonation && !res.path.empty()) {
            res.detonationPos = res.path.back();
            res.detonationTime = elapsed;
            res.hasDetonation = true;
        }

        return res;
    }

} // namespace grenadesim
