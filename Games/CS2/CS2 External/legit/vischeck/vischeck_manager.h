#pragma once

#include "vischeck.h"
#include "../../cs/vectors/vector.h"
#include "../../cs/memory/memory.h"
#include <string>
#include <mutex>
#include <atomic>
#include <cstdint>
#include <deque>

#include <unordered_map>

namespace vischeck {

// Result of a penetration (auto-wall) trace from start to end.
struct VisPenetrationInfo {
    bool reachable = false;        // ray reaches `end` through penetrable geo only
    int penetrations = 0;          // penetrable surface crossings
    float penetratedDist = 0.0f;   // span between first and last penetrable hit
    float distance = 0.0f;         // total ray length (eye -> target)
    int blockingMesh = -1;         // mesh that finally stopped the ray (-1 = reached)
};

class VisCheckManager {
public:
    static VisCheckManager& Get();

    void Initialize();
    void PreloadAllMaps();
    void Update(Memory& mem, uintptr_t client);
    void Shutdown();

    // Check if line-of-sight between two 3D points is clear of map collision
    bool IsVisible(const ::Vector3& start, const ::Vector3& end);

    // Same check but cached for ~ttlMs: ESP/chams re-ask the same
    // eye->target rays every frame, so a short TTL removes ~all of the
    // duplicate BVH traversals. Aimbot/SemiRage keep using IsVisible (fresh).
    bool IsVisibleCached(const ::Vector3& start, const ::Vector3& end, int ttlMs = 80);

    // Cast a ray against the loaded map geometry. Returns true if it hits within maxDistance.
    // hitDistance is the Euclidean distance to the closest impact.
    // If hitNormal is non-null it receives the impact surface normal (oriented against the ray).
    bool Raycast(const ::Vector3& origin, const ::Vector3& direction, float maxDistance, float& hitDistance,
                 ::Vector3* hitNormal = nullptr, int* hitMesh = nullptr,
                 unsigned long long skipMeshMask = 0, float clipEdgeMin = 0.0f);

    // Sample the ground height at a given 2D position (X/Y).
    // Returns true if walkable ground was found within maxDistance below rayStartZ.
    bool GetGroundHeight(float x, float y, float rayStartZ, float maxDistance, float& groundZ);

    // Predict whether the player is about to run off an edge.
    // origin: current player origin (feet).
    // velocity: current player velocity.
    // checkDistance: how far ahead (in the velocity direction) to sample.
    // If debugInfo is non-null, it receives a human-readable trace report.
    // Returns true if there is no ground ahead within reasonable distance.
    bool PredictEdge(const ::Vector3& origin, const ::Vector3& velocity, float checkDistance = 8.0f,
                     std::string* debugInfo = nullptr);

    // Auto-wall trace: walks the ray through surfaces whose mesh is flagged
    // penetrable for the current map (hulls). Returns false on maps where no
    // penetrable mask exists (inferno/nuke) or when solid geo blocks the ray.
    // Results are cached ~60ms on a quantized grid like IsVisibleCached.
    bool CanPenetrate(const ::Vector3& start, const ::Vector3& end,
                      VisPenetrationInfo* info = nullptr);

    bool HasMap() const;
    std::string GetCurrentMapName() const;
    std::string GetMapStatus() const;
    bool LoadMap(const std::string& mapName);

    std::vector<std::string> GetAvailableMaps() const;
    void SetAutoDetect(bool enable);
    bool IsAutoDetect() const;

private:
    VisCheckManager() = default;
    ~VisCheckManager() = default;

    std::string ResolveMapDirectory() const;
    std::string ReadCurrentMapName(Memory& mem, uintptr_t client);
    // Caller must hold m_mutex. LRU bookkeeping for m_mapCache: refreshes
    // `clean` to the front and evicts the oldest maps beyond the cap.
    void NoteMapUsedLocked(const std::string& clean);

    // TTL visibility cache (ESP/chams). Keyed by endpoints quantized to a
    // ~16u grid; cleared automatically when the loaded map changes.
    struct VisKey {
        int x1, y1, z1, x2, y2, z2;
        bool operator==(const VisKey& o) const {
            return x1 == o.x1 && y1 == o.y1 && z1 == o.z1 &&
                   x2 == o.x2 && y2 == o.y2 && z2 == o.z2;
        }
    };
    struct VisKeyHash {
        size_t operator()(const VisKey& k) const {
            size_t h = 1469598103934665603ull;
            auto mix = [&](int v) {
                h ^= static_cast<size_t>(v + 0x10000);
                h *= 1099511628211ull;
            };
            mix(k.x1); mix(k.y1); mix(k.z1); mix(k.x2); mix(k.y2); mix(k.z2);
            return h;
        }
    };
    struct VisEntry { bool result; uint64_t timeMs; };
    std::unordered_map<VisKey, VisEntry, VisKeyHash> m_visCache;
    std::string m_visCacheMap;
    mutable std::mutex m_visCacheMutex;

    // Short-TTL cache for CanPenetrate (auto-wall): same quantized key,
    // stores the full trace result.
    std::unordered_map<VisKey, std::pair<VisPenetrationInfo, uint64_t>, VisKeyHash> m_penCache;

    std::unordered_map<std::string, std::shared_ptr<VisCheck>> m_mapCache;
    std::deque<std::string> m_mapOrder; // canonical map names, MRU first
    std::shared_ptr<VisCheck> m_activeChecker;
    mutable std::mutex m_mutex;
    std::string m_currentMap;
    std::string m_status = "No map loaded";
    std::atomic<bool> m_hasMap{ false };
    std::atomic<bool> m_isLoading{ false };
    std::atomic<bool> m_autoDetect{ true };
};

} // namespace vischeck

// C-style interface for easy calls from ESP, Chams, and Aimbot
bool VisCheck_IsVisible(const Vector3& start, const Vector3& end);
bool VisCheck_IsVisibleCached(const Vector3& start, const Vector3& end, int ttlMs = 80);
bool VisCheck_CanPenetrate(const Vector3& start, const Vector3& end,
                           vischeck::VisPenetrationInfo* info = nullptr);
// Rough damage estimate for a wallbang shot: weapon base damage x range
// falloff x per-surface retention. Heuristic only (no material data) —
// used as a minimum-damage gate for auto-wall features.
float VisCheck_EstimateDamage(uint16_t weaponId, const vischeck::VisPenetrationInfo& info);
// Primary auto-wall hit check: estimated damage dealt to `end` when the ray
// start->end crosses penetrable surfaces only. Returns 0.0f when the shot is
// not wallbangable (solid blocker, no map/mask, or no penetrations).
// `info` receives the VisPenetrationInfo when non-null.
float VisCheck_EstimateHitDamage(uint16_t weaponId, const Vector3& start, const Vector3& end,
                                 vischeck::VisPenetrationInfo* info = nullptr);
bool VisCheck_HasMap();
void VisCheck_Update(Memory& mem, uintptr_t client);
std::string VisCheck_GetStatus();
bool VisCheck_ForceMap(const std::string& mapName);
std::vector<std::string> VisCheck_GetAvailableMaps();
std::string VisCheck_GetCurrentMap();
void VisCheck_SetAutoDetect(bool enable);
bool VisCheck_IsAutoDetect();
void VisCheck_PreloadAllMaps();

// Edge-jump helpers
bool VisCheck_Raycast(const Vector3& origin, const Vector3& direction, float maxDistance, float& hitDistance,
                      Vector3* hitNormal = nullptr, int* hitMesh = nullptr,
                      unsigned long long skipMeshMask = 0, float clipEdgeMin = 0.0f);
bool VisCheck_GetGroundHeight(float x, float y, float rayStartZ, float maxDistance, float& groundZ);
bool VisCheck_PredictEdge(const Vector3& origin, const Vector3& velocity, float checkDistance = 8.0f,
                          std::string* debugInfo = nullptr);
