#include "SmokeTimer.h"
#include "../../../cs/entity_list.h"
#include "../../../cs/game_globals.h"
#include "../../../cs/offsets/offsets.h"
#include "../../../cs/settings/Settings.h"
#include "../../../cs/render/render.h"
#include "../../../cs/vectors/view_matrix.hpp"
#include "../../../ImGui/imgui.h"
#include "../../vischeck/vischeck_manager.h"
#include "../GrenadePrediction/grenade_sim.h"

#include <string>
#include <vector>
#include <unordered_set>
#include <unordered_map>
#include <mutex>
#include <thread>
#include <chrono>
#include <algorithm>
#include <cstdio>
#include <cfloat>
#include <cmath>
#include <cstring>

enum class GrenadeProjectileType {
    SMOKE = 0,
    FIRE = 1,      // Molotov + Incendiary
    HE = 2,
    FLASH = 3,
    DECOY = 4
};

struct ActiveTimer {
    uintptr_t entity = 0;
    int slot = -1; // entity-list index, used to validate the entity is still alive
    GrenadeProjectileType type = GrenadeProjectileType::SMOKE;
    float spawnTime = 0.0f;
    float createdAt = 0.0f;
    Vector3 origin{};
    float remainingTime = 0.0f;
    bool deployed = true;
    bool detached = false; // entity gone, frozen at last pos, counting down
    int missCount = 0;

    // Fire nades: when the projectile vanishes we don't know yet if it
    // ignited (inferno entity spawns) or air-burst/duded. awaitingFire
    // holds the card in a short grace period until an inferno entity is
    // seen near the last position — otherwise the card is removed.
    bool awaitingFire = false;
    float fireGraceStart = 0.0f;

    // Predicted flight path of a live enemy projectile (refreshed ~8Hz).
    std::vector<Vector3> trajPath;
    Vector3 trajEnd{};
    bool trajValid = false;
    bool trajIgnite = false;
    std::chrono::steady_clock::time_point trajNextSim{};
};

// Candidate seen in the entity list but not yet shown.
// Requires CONFIRM_HITS consecutive sightings -> kills 1-frame ghosts
// (freed slots, transient reads) that caused phantom / reappearing cards.
struct PendingSpot {
    GrenadeProjectileType type = GrenadeProjectileType::SMOKE;
    Vector3 pos{};
    int slot = -1;
    int hits = 0;
};

static std::vector<ActiveTimer> g_timers;
static std::mutex g_timersMutex;
static std::unordered_map<uintptr_t, PendingSpot> g_pending;

// Positions of live "inferno" entities from the last entity scan, used to
// confirm a molotov/incendiary actually ignited before showing burn time.
static std::vector<Vector3> g_infernoPositions;
static constexpr float FIRE_CONFIRM_TIMEOUT = 1.5f;
static constexpr float FIRE_CONFIRM_RADIUS = 280.0f;

static constexpr float DUPLICATE_DISTANCE = 280.0f;
static constexpr int CONFIRM_HITS = 2;        // scans required before a card appears
static constexpr int GONE_TICKS = 3;          // missed validations before entity counts as destroyed
static constexpr float FIRE_IMPACT_WINDOW = 2.5f; // projectile gone before this = hit ground, burn starts
static constexpr float SMOKE_LINGER_EXTRA = 6.0f; // keep a live smoke at 0.0s past 18s (bloom/fade lag)
static constexpr float SMOKE_DEPLOY_TIMEOUT = 8.0f; // dud that never blooms gets cleaned up
static constexpr float DEAD_REMEMBER_TIME = 60.0f;  // how long a detonation site stays blacklisted
static constexpr float DEAD_MOVE_TOLERANCE = 50.0f; // moved further than this = slot reused by a new nade

// Detonation sites: dead projectile corpses linger in the entity list with the
// same address + classname, so a pure countdown expiry re-detects the corpse
// forever (expire -> re-promote -> expire = indicator spam). Remembering the
// dead address kills the loop. If the slot is later reused by a genuinely new
// nade, it will have moved away from the death spot -> unmark and track it.
struct DeadMark {
    Vector3 pos{};
    bool hasPos = false;
    float time = 0.0f;
};

static std::unordered_map<uintptr_t, DeadMark> g_dead;

static float s_lastGoodTime = 0.0f;
static std::chrono::steady_clock::time_point s_lastVisUpdate{};

static grenadesim::Type ToSimType(GrenadeProjectileType type)
{
    switch (type) {
    case GrenadeProjectileType::SMOKE:  return grenadesim::Type::SMOKE;
    case GrenadeProjectileType::FIRE:   return grenadesim::Type::MOLOTOV;
    case GrenadeProjectileType::HE:     return grenadesim::Type::HE;
    case GrenadeProjectileType::FLASH:  return grenadesim::Type::FLASH;
    case GrenadeProjectileType::DECOY:  return grenadesim::Type::DECOY;
    }
    return grenadesim::Type::NONE;
}

static uintptr_t ReadSlotEntity(Memory& mem, uintptr_t entity_list, int slot) {
    if (slot < 0 || !entity_list) return 0;
    return EntityList::GetEntity(mem, entity_list, slot);
}

static void MarkDead(uintptr_t entity, const Vector3& pos, bool hasPos, float currentTime) {
    if (!entity) return;
    DeadMark m{};
    m.pos = pos;
    m.hasPos = hasPos;
    m.time = currentTime;
    g_dead[entity] = m;
}

// True if this address is a known corpse that hasn't moved (slot reuse by a
// new nade shows up as movement away from the death spot -> unmark it).
// Must be called with the locks held (same as everything else here).
static bool IsCorpse(uintptr_t entity, const Vector3& pos, bool hasPos, float currentTime) {
    auto it = g_dead.find(entity);
    if (it == g_dead.end()) return false;
    if ((currentTime - it->second.time) > DEAD_REMEMBER_TIME) {
        g_dead.erase(it);
        return false;
    }
    if (hasPos && it->second.hasPos && it->second.pos.DistTo(pos) > DEAD_MOVE_TOLERANCE) {
        g_dead.erase(it); // same address, but it moved: slot reused by a new nade
        return false;
    }
    return true;
}

static float GetDurationForType(GrenadeProjectileType type) {
    switch (type) {
    case GrenadeProjectileType::SMOKE: return 18.0f;
    case GrenadeProjectileType::FIRE:  return 7.0f; // molotov / inferno burn time
    case GrenadeProjectileType::HE:    return 1.5f; // backstop only: entity-gone is the primary removal
    case GrenadeProjectileType::FLASH: return 1.6f; // measured: pops when a 2.0s timer showed 0.4s
    case GrenadeProjectileType::DECOY: return 15.0f;
    }
    return 18.0f;
}

static const char* GetLabelForType(GrenadeProjectileType type) {
    switch (type) {
    case GrenadeProjectileType::SMOKE: return "SMOKE";
    case GrenadeProjectileType::FIRE:  return "FIRE";
    case GrenadeProjectileType::HE:    return "HE";
    case GrenadeProjectileType::FLASH: return "FLASH";
    case GrenadeProjectileType::DECOY: return "DECOY";
    }
    return "GRENADE";
}

static RGBs GetColorForType(GrenadeProjectileType type) {
    switch (type) {
    case GrenadeProjectileType::SMOKE: return g_Settings.smokeTimer.smokeColor;
    case GrenadeProjectileType::FIRE:  return g_Settings.smokeTimer.fireColor;
    case GrenadeProjectileType::HE:    return g_Settings.smokeTimer.heColor;
    case GrenadeProjectileType::FLASH: return g_Settings.smokeTimer.flashColor;
    case GrenadeProjectileType::DECOY: return g_Settings.smokeTimer.decoyColor;
    }
    return { 1.0f, 1.0f, 1.0f };
}

static bool ReadEntityPosition(Memory& mem, uintptr_t entity, Vector3& out) {
    uintptr_t node = mem.Read<uintptr_t>(entity + offset::m_pGameSceneNode);
    if (node) {
        Vector3 pos = mem.Read<Vector3>(node + offset::m_vecAbsOrigin);
        if (pos.IsValid()) {
            out = pos;
            return true;
        }
    }

    Vector3 oldOrigin = mem.Read<Vector3>(entity + offset::m_vOldOrigin);
    if (oldOrigin.IsValid() && !(oldOrigin.x == 0 && oldOrigin.y == 0 && oldOrigin.z == 0)) {
        out = oldOrigin;
        return true;
    }
    return false;
}

void UpdateSmokeTimers(Memory& mem, std::uintptr_t client) {
    while (true) {
        if (!g_Settings.smokeTimer.enabled) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }

        uintptr_t entity_list = GameGlobals::GetEntityList(mem, client);
        if (!entity_list) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        uintptr_t globalVars = GameGlobals::GetGlobalVars(mem, client);
        float rawTime = globalVars ? mem.Read<float>(globalVars + 0x30) : 0.0f;

        // Keep the collision map warm so enemy nade trajectories stay accurate
        // even when the local grenade prediction / vischeck ESP is off.
        if (g_Settings.smokeTimer.showTrajectory) {
            auto nowSteady = std::chrono::steady_clock::now();
            if (nowSteady - s_lastVisUpdate > std::chrono::milliseconds(250)) {
                s_lastVisUpdate = nowSteady;
                VisCheck_Update(mem, client);
            }
        }
        const float prevGood = s_lastGoodTime;
        float currentTime = rawTime;
        // Clock unreadable: freeze timers instead of killing them with garbage math.
        if (currentTime <= 0.0f) currentTime = prevGood;
        else s_lastGoodTime = currentTime;

        {
            std::lock_guard<std::mutex> lock(g_timersMutex);

            // Clock jumped backwards = map/server change: all tracked entities are stale.
            if (rawTime > 0.0f && prevGood > 0.0f && (prevGood - rawTime) > 5.0f) {
                g_timers.clear();
                g_pending.clear();
                g_dead.clear();
                s_lastGoodTime = rawTime;
                currentTime = rawTime;
            }

            // ---- 1. Validate liveness + tick active timers ----
            for (auto it = g_timers.begin(); it != g_timers.end();) {
                ActiveTimer& timer = *it;
                const float duration = GetDurationForType(timer.type);

                // The slot must still hold the same entity, otherwise it detonated / was removed.
                if (!timer.detached && timer.slot >= 0) {
                    if (timer.entity != 0 && ReadSlotEntity(mem, entity_list, timer.slot) == timer.entity) {
                        timer.missCount = 0;
                        ReadEntityPosition(mem, timer.entity, timer.origin);
                    }
                    else {
                        timer.missCount++;
                    }
                }

                if (!timer.detached && timer.missCount >= GONE_TICKS) {
                    const bool knownPos = timer.origin.IsValid() &&
                        !(timer.origin.x == 0.0f && timer.origin.y == 0.0f && timer.origin.z == 0.0f);
                    if (timer.type == GrenadeProjectileType::HE ||
                        timer.type == GrenadeProjectileType::FLASH) {
                        // Detonated: remove immediately and blacklist the address so the
                        // lingering corpse can never re-promote (that was the spam loop).
                        MarkDead(timer.entity, timer.origin, knownPos, currentTime);
                        it = g_timers.erase(it);
                        continue;
                    }
                    else if (timer.type == GrenadeProjectileType::FIRE) {
                        float elapsed = currentTime - timer.spawnTime;
                        if (elapsed >= 0.0f && elapsed < FIRE_IMPACT_WINDOW) {
                            // Flying projectile -> possible ignition: hold the
                            // card in awaitingFire until an inferno entity is
                            // seen nearby, or drop it as an air-burst/dud.
                            timer.detached = true;
                            timer.missCount = 0;
                            timer.awaitingFire = true;
                            timer.fireGraceStart = currentTime;
                            timer.remainingTime = duration;
                        }
                        else {
                            // Burned out (inferno entity deleted).
                            MarkDead(timer.entity, timer.origin, true, currentTime);
                            it = g_timers.erase(it);
                            continue;
                        }
                    }
                    else if (timer.type == GrenadeProjectileType::SMOKE) {
                        if (!timer.deployed) {
                            it = g_timers.erase(it); // dud, never bloomed
                            continue;
                        }
                        timer.detached = true; // keep counting at frozen pos
                        timer.missCount = 0;
                    }
                    else { // DECOY: keep counting at frozen pos
                        timer.detached = true;
                        timer.missCount = 0;
                    }
                }

                // Fire confirm: an awaitingFire card only becomes a real burn
                // timer once an inferno entity shows up near the impact spot.
                // No inferno within the grace window = air-burst / dud -> drop.
                if (timer.awaitingFire) {
                    bool ignited = false;
                    if (timer.origin.IsValid()) {
                        for (const Vector3& ip : g_infernoPositions) {
                            if (ip.DistTo(timer.origin) < FIRE_CONFIRM_RADIUS) {
                                ignited = true;
                                break;
                            }
                        }
                    }
                    if (ignited) {
                        timer.awaitingFire = false;
                        timer.spawnTime = currentTime;
                        timer.remainingTime = duration;
                    }
                    else if ((currentTime - timer.fireGraceStart) > FIRE_CONFIRM_TIMEOUT) {
                        MarkDead(timer.entity, timer.origin, true, currentTime);
                        it = g_timers.erase(it);
                        continue;
                    }
                }

                // Enemy nade trajectory: re-simulate the flight path while the
                // projectile is alive and actually moving through the air.
                if (!timer.detached && timer.missCount == 0 && timer.entity != 0) {
                    auto simNow = std::chrono::steady_clock::now();
                    if (simNow >= timer.trajNextSim) {
                        // 250ms refresh: each sim is ~190 raycasts; on big
                        // maps (cache/inferno) 8Hz per projectile hurt FPS.
                        timer.trajNextSim = simNow + std::chrono::milliseconds(250);
                        Vector3 vel = mem.Read<Vector3>(timer.entity + offset::m_vecVelocity);
                        if (grenadesim::VecLen(vel) > 50.0f) {
                            Vector3 start = timer.origin + Vector3(0.0f, 0.0f, 4.0f);
                            unsigned long long skipMeshes =
                                grenadesim::ProjectileSkipMaskForMap(VisCheck_GetCurrentMap());
                            float clipEdge =
                                grenadesim::ProjectileClipEdgeForMap(VisCheck_GetCurrentMap());
                            // The nade has already been flying since it was
                            // thrown (~spawnTime): only the REMAINING fuse
                            // counts, so the predicted line ends where the
                            // projectile will actually detonate.
                            auto simType = ToSimType(timer.type);
                            float fuseOverride = -1.0f;
                            if (grenadesim::IsTimedFuse(simType)) {
                                fuseOverride = grenadesim::FUSE_HE_FLASH_DECOY -
                                    (currentTime - timer.spawnTime);
                            }
                            else if (grenadesim::IsFire(simType)) {
                                fuseOverride = grenadesim::FIRE_AIR_FUSE -
                                    (currentTime - timer.spawnTime);
                            }
                            // -1 = smoke (no fuse); anything else clamps to a
                            // minimal stub when the nade is already overdue.
                            if (fuseOverride != -1.0f)
                                fuseOverride = (std::max)(fuseOverride, 0.05f);

                            auto res = grenadesim::Simulate(start, vel, simType,
                                VisCheck_HasMap(), timer.origin.z - 200.0f,
                                skipMeshes, clipEdge, fuseOverride);
                            // Compute the end point BEFORE moving res.path —
                            // back() on a moved-from vector reads nullptr-12.
                            Vector3 trajEnd = res.hasDetonation ? res.detonationPos
                                : (res.path.empty() ? start : res.path.back());
                            timer.trajPath = std::move(res.path);
                            timer.trajEnd = trajEnd;
                            timer.trajIgnite = res.detonationIsIgnite;
                            timer.trajValid = !timer.trajPath.empty();
                        }
                        else {
                            timer.trajValid = false;
                            timer.trajPath.clear();
                        }
                    }
                }
                else {
                    timer.trajValid = false;
                }

                // Smoke deploy watch (only while the entity is confirmed alive).
                if (timer.type == GrenadeProjectileType::SMOKE && !timer.deployed &&
                    !timer.detached && timer.missCount == 0) {
                    if (mem.Read<bool>(timer.entity + offset::m_bDidSmokeEffect)) {
                        timer.deployed = true;
                        timer.spawnTime = currentTime;
                    }
                    else if ((currentTime - timer.createdAt) > SMOKE_DEPLOY_TIMEOUT) {
                        it = g_timers.erase(it); // dud, never bloomed
                        continue;
                    }
                }

                if (timer.deployed) {
                    float elapsed = currentTime - timer.spawnTime;
                    if (elapsed < 0.0f) { // map change / clock reset
                        timer.spawnTime = currentTime;
                        elapsed = 0.0f;
                    }
                    timer.remainingTime = (std::max)(0.0f, duration - elapsed);
                }

                // Expiry. A deployed smoke whose entity is STILL alive past 18s
                // (bloom/fade lag) holds at zero instead of vanishing early.
                if (timer.deployed && timer.remainingTime <= 0.0f) {
                    bool linger = (timer.type == GrenadeProjectileType::SMOKE &&
                        !timer.detached && timer.missCount == 0 &&
                        (currentTime - timer.spawnTime) < duration + SMOKE_LINGER_EXTRA);
                    if (linger) {
                        timer.remainingTime = 0.05f;
                        ++it;
                        continue;
                    }
                    // Blacklist the address (lingering corpse) plus any same-type
                    // pending candidate sitting on this spot (e.g. the inferno entity
                    // left behind by a molotov, or a smoke-cloud swap) so neither can
                    // come back as a ghost card.
                    const bool knownPos = timer.origin.IsValid() &&
                        !(timer.origin.x == 0.0f && timer.origin.y == 0.0f && timer.origin.z == 0.0f);
                    MarkDead(timer.entity, timer.origin, knownPos, currentTime);
                    if (knownPos) {
                        for (auto pit = g_pending.begin(); pit != g_pending.end();) {
                            if (pit->second.type == timer.type &&
                                pit->second.pos.DistTo(timer.origin) < DUPLICATE_DISTANCE) {
                                MarkDead(pit->first, pit->second.pos, true, currentTime);
                                pit = g_pending.erase(pit);
                            }
                            else {
                                ++pit;
                            }
                        }
                    }
                    it = g_timers.erase(it);
                    continue;
                }
                ++it;
            }

            // ---- 2. Scan for new grenades (2-confirm: no single-frame ghosts) ----
            std::unordered_set<uintptr_t> blocked;
            for (const auto& t : g_timers) {
                // Only live, attached timers block: a detached (frozen) timer must not
                // swallow a genuinely new nade that reused the same entity address.
                if (!t.detached && t.missCount == 0 && t.entity != 0)
                    blocked.insert(t.entity);
            }

            struct Promotion { uintptr_t entity; PendingSpot spot; };
            std::vector<Promotion> toPromote;
            toPromote.reserve(32); // bounded by entity count; avoids realloc churn
            std::unordered_set<uintptr_t> visited;
            g_infernoPositions.clear();

            // Class names are stable per entity: cache them keyed by the
            // entity's info pointer so the 960-slot scan doesn't pay 2 extra
            // RPM calls (typePtr + 128B name) for every entity every 40ms.
            // A recycled slot shows up as a different infoPtr -> re-read.
            struct ClassCacheEntry { uintptr_t infoPtr = 0; char name[64] = {}; };
            static std::unordered_map<uintptr_t, ClassCacheEntry> g_classCache;

            for (int i = 64; i < 1024; ++i) {
                uintptr_t entity = EntityList::GetEntity(mem, entity_list, i);
                if (!entity || blocked.count(entity)) continue;

                uintptr_t infoPtr = mem.Read<uintptr_t>(entity + 0x10);
                if (!infoPtr) continue;

                char className[128] = {};
                auto cit = g_classCache.find(entity);
                if (cit != g_classCache.end() && cit->second.infoPtr == infoPtr) {
                    snprintf(className, sizeof(className), "%s", cit->second.name);
                }
                else {
                    uintptr_t typePtr = mem.Read<uintptr_t>(infoPtr + 0x20);
                    if (!typePtr) continue;
                    mem.ReadArray(typePtr, className, sizeof(className) - 1);
                    ClassCacheEntry e{};
                    e.infoPtr = infoPtr;
                    snprintf(e.name, sizeof(e.name), "%s", className);
                    if (g_classCache.size() > 2048) g_classCache.clear();
                    g_classCache[entity] = e;
                }

                GrenadeProjectileType projType{};
                bool isValidType = false;

                if (strcmp(className, "smokegrenade_projectile") == 0 || strcmp(className, "smokegrenade") == 0) {
                    projType = GrenadeProjectileType::SMOKE;
                    isValidType = g_Settings.smokeTimer.showSmoke;
                }
                else if (strcmp(className, "molotov_projectile") == 0 ||
                    strcmp(className, "inferno") == 0 ||
                    strcmp(className, "incendiarygrenade_projectile") == 0) {
                    projType = GrenadeProjectileType::FIRE;
                    isValidType = g_Settings.smokeTimer.showFire;
                }
                else if (strcmp(className, "hegrenade_projectile") == 0) {
                    projType = GrenadeProjectileType::HE;
                    isValidType = g_Settings.smokeTimer.showHe;
                }
                else if (strcmp(className, "flashbang_projectile") == 0) {
                    projType = GrenadeProjectileType::FLASH;
                    isValidType = g_Settings.smokeTimer.showFlash;
                }
                else if (strcmp(className, "decoy_projectile") == 0) {
                    projType = GrenadeProjectileType::DECOY;
                    isValidType = g_Settings.smokeTimer.showDecoy;
                }

                // Live fire volume: record its position so awaitingFire
                // timers can confirm a molotov/incendiary actually ignited.
                if (strcmp(className, "inferno") == 0) {
                    Vector3 ipos{};
                    if (ReadEntityPosition(mem, entity, ipos))
                        g_infernoPositions.push_back(ipos);
                }

                if (!isValidType) continue;

                Vector3 pos{};
                bool hasPos = ReadEntityPosition(mem, entity, pos);

                // Known corpse (detonation site): never accumulate, never promote.
                // A corpse whose slot got reused by a new nade unmarks itself by moving.
                if (IsCorpse(entity, pos, hasPos, currentTime)) continue;
                visited.insert(entity);

                auto pit = g_pending.find(entity);
                if (pit == g_pending.end()) {
                    PendingSpot p{};
                    p.type = projType;
                    p.pos = pos;
                    p.slot = i;
                    p.hits = 1;
                    g_pending.emplace(entity, p);
                }
                else {
                    pit->second.hits++;
                    pit->second.slot = i;
                    pit->second.type = projType;
                    if (hasPos) pit->second.pos = pos;
                    if (pit->second.hits >= CONFIRM_HITS) {
                        // Copy before push_back: keeps the spot valid even if
                        // the map rehashes while the vector reallocates.
                        PendingSpot spotCopy = pit->second;
                        toPromote.push_back(Promotion{ entity, spotCopy });
                    }
                }
            }

            // Drop candidates that vanished before confirming (freed slots, bad reads).
            for (auto pit = g_pending.begin(); pit != g_pending.end();) {
                if (!visited.count(pit->first)) pit = g_pending.erase(pit);
                else ++pit;
            }

            // Promote confirmed candidates (dedup vs actives AND same-scan promotions).
            for (const auto& pr : toPromote) {
                g_pending.erase(pr.entity);
                if (blocked.count(pr.entity)) continue;

                // Belt and suspenders: re-check the corpse list with the fresh position.
                {
                    const Vector3& pp = pr.spot.pos;
                    bool ppHas = pp.IsValid() && !(pp.x == 0.0f && pp.y == 0.0f && pp.z == 0.0f);
                    if (IsCorpse(pr.entity, pp, ppHas, currentTime)) continue;
                }

                bool duplicate = false;
                for (const auto& t : g_timers) {
                    if (t.type == pr.spot.type && t.origin.DistTo(pr.spot.pos) < DUPLICATE_DISTANCE) {
                        duplicate = true;
                        break;
                    }
                }
                if (duplicate) continue;

                ActiveTimer timer{};
                timer.entity = pr.entity;
                timer.slot = pr.spot.slot;
                timer.type = pr.spot.type;
                timer.origin = pr.spot.pos;
                timer.createdAt = currentTime;

                if (pr.spot.type == GrenadeProjectileType::SMOKE) {
                    bool smokeActive = mem.Read<bool>(pr.entity + offset::m_bDidSmokeEffect);
                    timer.deployed = smokeActive;
                    timer.spawnTime = smokeActive ? currentTime : 0.0f;
                }
                else {
                    timer.deployed = true;
                    timer.spawnTime = currentTime;
                }

                timer.remainingTime = GetDurationForType(pr.spot.type);
                g_timers.push_back(std::move(timer));
                blocked.insert(pr.entity);
            }

            // Bound the death-list: drop marks older than the remember window.
            for (auto dit = g_dead.begin(); dit != g_dead.end();) {
                if ((currentTime - dit->second.time) > DEAD_REMEMBER_TIME) dit = g_dead.erase(dit);
                else ++dit;
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(40));
    }
}

static inline ImU32 ToColA(const RGBs& c, int a) {
    auto cl = [](float v) -> int {
        if (v < 0.0f) v = 0.0f;
        if (v > 1.0f) v = 1.0f;
        return static_cast<int>(v * 255.0f);
    };
    if (a < 0) a = 0;
    if (a > 255) a = 255;
    return IM_COL32(cl(c.r), cl(c.g), cl(c.b), a);
}

static const char* GetIconForType(GrenadeProjectileType type) {
    switch (type) {
    case GrenadeProjectileType::SMOKE: return "k";
    case GrenadeProjectileType::FIRE:  return "l";
    case GrenadeProjectileType::HE:    return "j";
    case GrenadeProjectileType::FLASH: return "i";
    case GrenadeProjectileType::DECOY: return "m";
    }
    return "j";
}

static float GetWorldRadiusForType(GrenadeProjectileType type) {
    switch (type) {
    case GrenadeProjectileType::SMOKE: return 150.0f;
    case GrenadeProjectileType::FIRE:  return 185.0f;
    case GrenadeProjectileType::HE:    return 350.0f; // danger ring, drawn only when about to pop
    default: return 0.0f;
    }
}

static inline void ShadowText(ImDrawList* draw, const ImVec2& pos, ImU32 col, const char* text) {
    draw->AddText(ImVec2(pos.x + 1.0f, pos.y + 1.0f), IM_COL32(0, 0, 0, 200), text);
    draw->AddText(pos, col, text);
}

static void DrawGrenadeGroundCircle(const Vector3& center, float radiusUnits, ImU32 col, float thickness, const view_matrix_t& vm, ImDrawList* draw) {
    constexpr int SEGS = 28;
    ImVec2 prev(0, 0);
    bool hasPrev = false;
    for (int j = 0; j <= SEGS; ++j) {
        float ang = static_cast<float>(j) / SEGS * 2.0f * 3.14159265f;
        Vector3 wp(center.x + std::cos(ang) * radiusUnits,
                   center.y + std::sin(ang) * radiusUnits,
                   center.z + 2.0f);
        Vector3 s = wp.WTS(vm);
        if (s.z < 0.01f || !s.IsValid()) { hasPrev = false; continue; }
        ImVec2 cur(s.x, s.y);
        if (hasPrev) draw->AddLine(prev, cur, col, thickness);
        prev = cur;
        hasPrev = true;
    }
}

void RenderSmokeTimers(Memory& mem, std::uintptr_t client) {
    if (!g_Settings.smokeTimer.enabled || !g_Settings.smokeTimer.showTimer)
        return;

    view_matrix_t viewMatrix = GameGlobals::GetViewMatrix(mem, client);

    // Local origin for distance readout
    Vector3 localOrigin{};
    bool hasLocal = false;
    {
        uintptr_t localPawn = GameGlobals::GetLocalPawn(mem, client);
        if (localPawn) {
            Vector3 o = mem.Read<Vector3>(localPawn + offset::m_vOldOrigin);
            if (o.IsValid()) { localOrigin = o; hasLocal = true; }
        }
    }

    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    const float now = static_cast<float>(ImGui::GetTime());

    const float uiScale = (std::max)(0.7f, (std::min)(1.5f, g_Settings.smokeTimer.scale));
    const bool wantIcon = g_Settings.smokeTimer.showIcon && WeaponIconFont != nullptr;
    const bool wantBg = g_Settings.smokeTimer.showBackground;
    const bool wantBar = g_Settings.smokeTimer.showProgressBar;
    const bool wantDist = g_Settings.smokeTimer.showDistance && hasLocal;
    const bool wantCircle = g_Settings.smokeTimer.showWorldCircle;
    const bool wantWarn = g_Settings.smokeTimer.showWarning;

    std::lock_guard<std::mutex> lock(g_timersMutex);

    for (const auto& timer : g_timers) {
        if (timer.remainingTime <= 0.0f && timer.deployed)
            continue;

        Vector3 screenPos = timer.origin.WTS(viewMatrix);
        if (screenPos.z < 0.01f || !screenPos.IsValid()) continue;

        const RGBs base = GetColorForType(timer.type);
        const char* label = GetLabelForType(timer.type);
        const char* icon = GetIconForType(timer.type);
        const float duration = GetDurationForType(timer.type);
        const float frac = timer.deployed && duration > 0.0f
            ? (std::max)(0.0f, (std::min)(1.0f, timer.remainingTime / duration))
            : 0.0f;

        // Urgency thresholds per type
        float warnAt = 3.0f;
        if (timer.type == GrenadeProjectileType::HE) warnAt = 0.8f;
        else if (timer.type == GrenadeProjectileType::FLASH) warnAt = 0.8f;
        else if (timer.type == GrenadeProjectileType::FIRE) warnAt = 2.0f;
        else if (timer.type == GrenadeProjectileType::DECOY) warnAt = 3.0f;
        const bool urgent = wantWarn && timer.deployed && timer.remainingTime <= warnAt;
        const float pulse = urgent ? (std::sin(now * 9.0f) * 0.5f + 0.5f) : 0.0f;

        // Fade out the last half second (smoke is exempt: a lingering smoke
        // holds at 0.0s while its entity is still alive and must stay visible).
        float fade = 1.0f;
        if (timer.type != GrenadeProjectileType::SMOKE && timer.deployed && timer.remainingTime < 0.5f)
            fade = (std::max)(0.0f, timer.remainingTime / 0.5f);

        // ---- Enemy trajectory: predicted flight path + end marker ----
        if (g_Settings.smokeTimer.showTrajectory && timer.trajValid && !timer.trajPath.empty()) {
            const ImU32 trajCol = ToColA(base, static_cast<int>(130.0f * fade));
            ImVec2 prevPt(0.0f, 0.0f);
            bool hasPrev = false;
            for (const Vector3& wp : timer.trajPath) {
                Vector3 sp = wp.WTS(viewMatrix);
                if (sp.z < 0.01f || !sp.IsValid()) { hasPrev = false; continue; }
                ImVec2 cur(static_cast<float>(sp.x), static_cast<float>(sp.y));
                if (hasPrev) draw->AddLine(prevPt, cur, trajCol, 1.75f);
                prevPt = cur;
                hasPrev = true;
            }
            Vector3 endSp = timer.trajEnd.WTS(viewMatrix);
            if (endSp.z >= 0.01f && endSp.IsValid()) {
                ImVec2 ec(static_cast<float>(endSp.x), static_cast<float>(endSp.y));
                draw->AddCircle(ec, 5.0f * uiScale, trajCol, 20, 1.5f);
                draw->AddCircleFilled(ec, 2.0f * uiScale, trajCol);
                const char* endLabel = timer.trajIgnite ? "IGNITE"
                    : grenadesim::IsTimedFuse(ToSimType(timer.type)) ? "BOOM" : "LAND";
                ImVec2 tsz = ImGui::CalcTextSize(endLabel);
                ShadowText(draw, ImVec2(ec.x - tsz.x * 0.5f, ec.y + 7.0f * uiScale),
                    ToColA(base, static_cast<int>(235.0f * fade)), endLabel);
            }
        }

        // ---- Time / status text ----
        char timeBuf[32];
        if (!timer.deployed) {
            int dots = static_cast<int>(now * 3.0f) % 4;
            char dotBuf[4] = {};
            for (int d = 0; d < dots; ++d) dotBuf[d] = '.';
            snprintf(timeBuf, sizeof(timeBuf), "DEPLOY%s", dotBuf);
        }
        else {
            int seconds = static_cast<int>(timer.remainingTime);
            int tenths = static_cast<int>((timer.remainingTime - static_cast<float>(seconds)) * 10.0f);
            if (tenths < 0) tenths = 0;
            if (tenths > 9) tenths = 9;
            snprintf(timeBuf, sizeof(timeBuf), "%d.%ds", seconds, tenths);
        }

        char distBuf[16] = {};
        if (wantDist) {
            float meters = timer.origin.DistTo(localOrigin) / 39.37f;
            if (meters < 0.0f) meters = 0.0f;
            if (meters > 999.0f) meters = 999.0f;
            snprintf(distBuf, sizeof(distBuf), "%.0fm", meters);
        }

        // ---- World ground circle (effect radius) ----
        if (wantCircle && timer.deployed) {
            float radius = GetWorldRadiusForType(timer.type);
            bool drawCircle = false;
            int circleAlpha = 0;
            if (timer.type == GrenadeProjectileType::SMOKE && radius > 0.0f) {
                drawCircle = true;
                circleAlpha = static_cast<int>((55.0f + 65.0f * frac) * fade);
            }
            else if (timer.type == GrenadeProjectileType::FIRE && radius > 0.0f) {
                drawCircle = true;
                circleAlpha = static_cast<int>((70.0f + 70.0f * frac) * fade);
            }
            else if (timer.type == GrenadeProjectileType::HE && radius > 0.0f && timer.remainingTime <= 1.0f) {
                drawCircle = true; // blast-danger ring right before the pop
                circleAlpha = static_cast<int>((90.0f + 110.0f * pulse) * fade);
            }
            if (drawCircle && circleAlpha > 4) {
                ImU32 c = (timer.type == GrenadeProjectileType::HE)
                    ? IM_COL32(255, 70, 70, circleAlpha)
                    : ToColA(base, circleAlpha);
                DrawGrenadeGroundCircle(timer.origin, radius, c, 1.5f * uiScale, viewMatrix, draw);
            }
        }

        // ---- Anchor marker: stem + diamond ----
        const float sx = screenPos.x;
        const float sy = screenPos.y;
        const ImU32 stemCol = ToColA(base, static_cast<int>(150.0f * fade));
        const ImU32 dotCol = ToColA(base, static_cast<int>(235.0f * fade));

        // Pulsing danger halo for imminent HE / flash pops
        if (urgent && (timer.type == GrenadeProjectileType::HE || timer.type == GrenadeProjectileType::FLASH)) {
            float r = (8.0f + pulse * 9.0f) * uiScale;
            draw->AddCircle(ImVec2(sx, sy), r, IM_COL32(255, 70, 70, static_cast<int>((110.0f + 110.0f * pulse) * fade)), 24, 2.0f);
        }

        // ---- Measure pill ----
        ImVec2 labelSz = ImGui::CalcTextSize(label);
        ImVec2 timeSz = ImGui::CalcTextSize(timeBuf);
        ImVec2 distSz = wantDist ? ImGui::CalcTextSize(distBuf) : ImVec2(0, 0);

        const float padX = 9.0f * uiScale;
        const float gap = 6.0f * uiScale;
        const float badgeD = wantIcon ? 20.0f * uiScale : 0.0f;

        float pillW = padX * 2.0f + badgeD + (wantIcon ? gap : 0.0f)
            + labelSz.x + gap + timeSz.x
            + (wantDist ? gap + 3.0f * uiScale + distSz.x : 0.0f);
        const float minW = 92.0f * uiScale;
        if (pillW < minW) pillW = minW;

        const float barReserve = (wantBar && wantBg) ? 8.0f * uiScale : 0.0f;
        const float pillH = 26.0f * uiScale + barReserve;
        const float lift = 54.0f * uiScale;

        ImVec2 pillMin(sx - pillW * 0.5f, sy - lift - pillH);
        ImVec2 pillMax(sx + pillW * 0.5f, sy - lift);

        // Stem connects world point to the card
        draw->AddLine(ImVec2(sx, sy - 5.0f * uiScale), ImVec2(sx, pillMax.y + 1.0f), stemCol, 1.5f * uiScale);

        // Diamond marker at the exact world position
        {
            const float r = 4.5f * uiScale;
            ImVec2 pTop(sx, sy - r), pRight(sx + r, sy), pBot(sx, sy + r), pLeft(sx - r, sy);
            draw->AddQuadFilled(pTop, pRight, pBot, pLeft, IM_COL32(0, 0, 0, static_cast<int>(160.0f * fade)));
            const float r2 = 3.2f * uiScale;
            draw->AddQuadFilled(ImVec2(sx, sy - r2), ImVec2(sx + r2, sy), ImVec2(sx, sy + r2), ImVec2(sx - r2, sy), dotCol);
            draw->AddCircleFilled(ImVec2(sx, sy), 1.4f * uiScale, IM_COL32(255, 255, 255, static_cast<int>(230.0f * fade)));
        }

        if (!wantBg) {
            // Minimal fallback: shadowed texts + thin bar, no card
            ImVec2 lPos(sx - (labelSz.x + gap + timeSz.x) * 0.5f, pillMin.y + 4.0f * uiScale);
            ShadowText(draw, lPos, IM_COL32(235, 240, 248, static_cast<int>(255 * fade)), label);
            ImU32 tCol = urgent ? IM_COL32(255, 90, 90, static_cast<int>(255 * fade)) : ToColA(base, static_cast<int>(255 * fade));
            ShadowText(draw, ImVec2(lPos.x + labelSz.x + gap, lPos.y), tCol, timeBuf);
            if (wantBar) {
                float bw = pillW - 16.0f * uiScale;
                ImVec2 b0(sx - bw * 0.5f, pillMax.y - 2.0f * uiScale);
                ImVec2 b1(sx + bw * 0.5f, pillMax.y);
                draw->AddRectFilled(b0, b1, IM_COL32(0, 0, 0, static_cast<int>(140 * fade)), 2.0f);
                if (!timer.deployed) {
                    float sw = 20.0f * uiScale;
                    float off = std::fmod(now * 60.0f * uiScale, bw + sw) - sw;
                    draw->AddRectFilled(ImVec2(b0.x + off, b0.y), ImVec2(b0.x + off + sw, b1.y), ToColA(base, static_cast<int>(230 * fade)), 2.0f);
                }
                else {
                    float fw = bw * frac;
                    ImU32 fCol = urgent ? IM_COL32(255, 80, 80, static_cast<int>(235 * fade)) : ToColA(base, static_cast<int>(235 * fade));
                    if (fw > 0.5f) draw->AddRectFilled(b0, ImVec2(b0.x + fw, b1.y), fCol, 2.0f);
                }
            }
            continue;
        }

        const float rounding = 8.0f * uiScale;

        // Urgent outer glow
        if (urgent) {
            int ga = static_cast<int>((26.0f + 30.0f * pulse) * fade);
            draw->AddRectFilled(ImVec2(pillMin.x - 3, pillMin.y - 3), ImVec2(pillMax.x + 3, pillMax.y + 3),
                IM_COL32(255, 70, 70, ga), rounding + 3.0f);
        }

        // Card: drop shadow, body, border, top accent
        draw->AddRectFilled(ImVec2(pillMin.x + 1, pillMin.y + 2), ImVec2(pillMax.x + 1, pillMax.y + 2),
            IM_COL32(0, 0, 0, static_cast<int>(95 * fade)), rounding);
        draw->AddRectFilled(pillMin, pillMax, IM_COL32(9, 14, 26, static_cast<int>(222 * fade)), rounding);

        int borderA = urgent ? static_cast<int>(215 + 40 * pulse) : 185;
        if (borderA > 255) borderA = 255;
        ImU32 borderCol = (urgent && (timer.type == GrenadeProjectileType::HE || timer.type == GrenadeProjectileType::FLASH))
            ? IM_COL32(255, 90, 90, static_cast<int>(borderA * fade))
            : ToColA(base, static_cast<int>(borderA * fade));
        draw->AddRect(pillMin, pillMax, borderCol, rounding, 0, 1.5f);

        // Top accent strip
        draw->AddLine(ImVec2(pillMin.x + 10.0f * uiScale, pillMin.y + 1.5f),
                      ImVec2(pillMax.x - 10.0f * uiScale, pillMin.y + 1.5f),
                      ToColA(base, static_cast<int>(235 * fade)), 2.0f);

        // ---- Card content ----
        const float contentTop = pillMin.y + 3.0f * uiScale;
        const float contentH = 24.0f * uiScale;
        float cx = pillMin.x + padX;

        // Icon badge
        if (wantIcon) {
            ImVec2 center(cx + 9.0f * uiScale, contentTop + contentH * 0.5f);
            float br = 9.0f * uiScale;
            if (!timer.deployed) {
                float pr = br + (std::sin(now * 6.0f) * 0.5f + 0.5f) * 2.5f * uiScale;
                draw->AddCircle(center, pr, ToColA(base, static_cast<int>(120 * fade)), 20, 1.5f);
            }
            draw->AddCircleFilled(center, br, ToColA(base, static_cast<int>(245 * fade)));
            draw->AddCircle(center, br, IM_COL32(0, 0, 0, static_cast<int>(110 * fade)), 20, 1.0f);
            const float iconFontSize = 13.0f * uiScale;
            ImVec2 gSz = WeaponIconFont->CalcTextSizeA(iconFontSize, FLT_MAX, 0.0f, icon);
            ImVec2 gPos(center.x - gSz.x * 0.5f, center.y - gSz.y * 0.5f);
            draw->AddText(WeaponIconFont, iconFontSize, gPos, IM_COL32(8, 12, 20, static_cast<int>(255 * fade)), icon);
            cx += badgeD + gap;
        }

        const float textY = contentTop + (contentH - labelSz.y) * 0.5f;

        // Label (white) + timer (colored / red when urgent)
        ShadowText(draw, ImVec2(cx, textY), IM_COL32(235, 240, 248, static_cast<int>(255 * fade)), label);
        cx += labelSz.x + gap;

        ImU32 timeCol;
        if (!timer.deployed) {
            int a = static_cast<int>((170.0f + 60.0f * (std::sin(now * 6.0f) * 0.5f + 0.5f)) * fade);
            timeCol = IM_COL32(200, 210, 225, a);
        }
        else if (urgent) {
            int a = static_cast<int>((225.0f + 30.0f * pulse) * fade);
            if (a > 255) a = 255;
            timeCol = IM_COL32(255, 95, 95, a);
        }
        else {
            timeCol = ToColA(base, static_cast<int>(255 * fade));
        }
        ShadowText(draw, ImVec2(cx, textY), timeCol, timeBuf);
        cx += timeSz.x;

        // Distance
        if (wantDist) {
            ImVec2 dotPos(cx + gap * 0.5f, textY);
            ShadowText(draw, dotPos, IM_COL32(90, 100, 115, static_cast<int>(255 * fade)), "·");
            ImVec2 dPos(cx + gap + 3.0f * uiScale, textY);
            ShadowText(draw, dPos, IM_COL32(148, 163, 184, static_cast<int>(255 * fade)), distBuf);
        }

        // ---- Progress bar ----
        if (wantBar) {
            ImVec2 b0(pillMin.x + 8.0f * uiScale, pillMax.y - 6.0f * uiScale);
            ImVec2 b1(pillMax.x - 8.0f * uiScale, pillMax.y - 3.0f * uiScale);
            draw->AddRectFilled(b0, b1, IM_COL32(255, 255, 255, static_cast<int>(26 * fade)), 2.0f);
            if (!timer.deployed) {
                float bw = b1.x - b0.x;
                float sw = 22.0f * uiScale;
                float off = std::fmod(now * 70.0f * uiScale, bw + sw) - sw;
                float x0 = b0.x + off;
                float x1 = x0 + sw;
                if (x0 < b0.x) x0 = b0.x;
                if (x1 > b1.x) x1 = b1.x;
                if (x1 > x0) draw->AddRectFilled(ImVec2(x0, b0.y), ImVec2(x1, b1.y), ToColA(base, static_cast<int>(230 * fade)), 2.0f);
            }
            else if (frac > 0.001f) {
                float fw = (b1.x - b0.x) * frac;
                ImU32 fCol = urgent ? IM_COL32(255, 85, 85, static_cast<int>(240 * fade)) : ToColA(base, static_cast<int>(240 * fade));
                draw->AddRectFilled(b0, ImVec2(b0.x + fw, b1.y), fCol, 2.0f);
            }
        }
    }
}