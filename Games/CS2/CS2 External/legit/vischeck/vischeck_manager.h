#pragma once

#include "vischeck.h"
#include "../../cs/vectors/vector.h"
#include "../../cs/memory/memory.h"
#include <string>
#include <mutex>
#include <atomic>

#include <unordered_map>

namespace vischeck {

class VisCheckManager {
public:
    static VisCheckManager& Get();

    void Initialize();
    void PreloadAllMaps();
    void Update(Memory& mem, uintptr_t client);
    void Shutdown();

    // Check if line-of-sight between two 3D points is clear of map collision
    bool IsVisible(const ::Vector3& start, const ::Vector3& end);

    // Cast a ray against the loaded map geometry. Returns true if it hits within maxDistance.
    // hitDistance is the Euclidean distance to the closest impact.
    bool Raycast(const ::Vector3& origin, const ::Vector3& direction, float maxDistance, float& hitDistance);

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

    std::unordered_map<std::string, std::shared_ptr<VisCheck>> m_mapCache;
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
bool VisCheck_Raycast(const Vector3& origin, const Vector3& direction, float maxDistance, float& hitDistance);
bool VisCheck_GetGroundHeight(float x, float y, float rayStartZ, float maxDistance, float& groundZ);
bool VisCheck_PredictEdge(const Vector3& origin, const Vector3& velocity, float checkDistance = 8.0f,
                          std::string* debugInfo = nullptr);
