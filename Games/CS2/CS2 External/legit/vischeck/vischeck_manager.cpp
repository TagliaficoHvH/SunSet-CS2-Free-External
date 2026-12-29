#include "vischeck_manager.h"
#include "../../cs/offsets/offsets.h"
#include "../misc/GrenadePrediction/grenade_sim.h"
#include <filesystem>
#include <fstream>
#include <thread>
#include <windows.h>
#include <iostream>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>
#include <iomanip>

namespace fs = std::filesystem;

namespace {
    std::string fmtFloat(float v) {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2) << v;
        return oss.str();
    }
}

namespace vischeck {

namespace {
    // Keep only the most recently used maps in RAM — each loaded VisCheck
    // holds a full-map BVH (~50-90MB), so an unbounded cache grows fast.
    constexpr size_t kMaxCachedMaps = 3;

    std::string CanonMapKey(const std::string& clean) {
        return clean.starts_with("de_") ? clean : ("de_" + clean);
    }
}

void VisCheckManager::NoteMapUsedLocked(const std::string& clean) {
    const std::string canon = CanonMapKey(clean);
    auto it = std::find(m_mapOrder.begin(), m_mapOrder.end(), canon);
    if (it != m_mapOrder.end()) m_mapOrder.erase(it);
    m_mapOrder.push_front(canon);
    while (m_mapOrder.size() > kMaxCachedMaps) {
        const std::string old = m_mapOrder.back();
        m_mapOrder.pop_back();
        const std::string oldAlt = old.starts_with("de_") ? old.substr(3) : ("de_" + old);
        m_mapCache.erase(old);
        m_mapCache.erase(oldAlt);
        // m_activeChecker keeps its own shared_ptr, so an evicted map that
        // is still active stays alive until the next map switch.
    }
}

static std::string CleanMapName(const std::string& raw) {
    std::string s = raw;
    std::replace(s.begin(), s.end(), '\\', '/');
    if (s.size() > 5 && s.substr(s.size() - 5) == ".vmdl") {
        s = s.substr(0, s.size() - 5);
    }
    if (s.size() > 4 && s.substr(s.size() - 4) == ".vpk") {
        s = s.substr(0, s.size() - 4);
    }
    if (s.size() > 6 && s.substr(s.size() - 6) == "/world") {
        s = s.substr(0, s.size() - 6);
    }
    size_t lastSlash = s.rfind('/');
    if (lastSlash != std::string::npos) {
        s = s.substr(lastSlash + 1);
    }
    std::string lower = s;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    static const char* kKnownMaps[] = {
        "ancient", "anubis", "mirage", "nuke", "dust2", "inferno",
        "vertigo", "overpass", "cache", "train", "cobblestone",
        "office", "italy", "agency", "threat"
    };
    for (const char* m : kKnownMaps) {
        if (lower == m) return "de_" + lower;
    }
    // Variant names (workshop, custom suffixes): if the detected string
    // CONTAINS a known map name, normalize to the official de_ map.
    for (const char* m : kKnownMaps) {
        if (lower.find(m) != std::string::npos) return "de_" + std::string(m);
    }
    return lower;
}

static std::string ReadStringFromProcess(Memory& mem, uintptr_t ptr, size_t maxLen = 128) {
    if (ptr < 0x10000ULL || ptr > 0x00007FFFFFFEFFFFULL) return "";
    std::string buf(maxLen, '\0');
    if (!mem.ReadRaw(ptr, buf.data(), maxLen)) return "";
    size_t nullPos = buf.find('\0');
    if (nullPos != std::string::npos) buf.resize(nullPos);
    return buf;
}

static bool IsValidMapString(const std::string& s) {
    if (s.empty() || s.length() < 3 || s.length() > 64) return false;
    if (s == "<empty>" || s == "empty" || s == "unnamed" || s == "none") return false;
    for (char c : s) {
        if (!std::isprint(static_cast<unsigned char>(c))) return false;
    }
    // Reject engine classes and entity names
    if (s.starts_with("C_") || s.starts_with("c_")) return false;
    if (s.find("physics") != std::string::npos || s.find("Physics") != std::string::npos) return false;
    if (s.find("trigger") != std::string::npos || s.find("Trigger") != std::string::npos) return false;
    if (s.find(' ') != std::string::npos) return false;

    std::string base = CleanMapName(s);
    std::string lower = base;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);

    // Must start with valid map prefixes or be a known map name
    if (lower.starts_with("de_") ||
        lower.starts_with("cs_") ||
        lower.starts_with("ar_") ||
        lower == "nuke" || lower == "mirage" || lower == "dust2" ||
        lower == "inferno" || lower == "vertigo" || lower == "ancient" ||
        lower == "anubis" || lower == "office" || lower == "italy" ||
        lower == "overpass" || lower == "train" || lower == "baggage" || lower == "shoots" ||
        lower == "cache" || lower == "cobblestone") {
        return true;
    }
    return false;
}

VisCheckManager& VisCheckManager::Get() {
    static VisCheckManager instance;
    return instance;
}

void VisCheckManager::Initialize() {
    std::string mapDir = ResolveMapDirectory();
    std::error_code ec;
    if (!fs::exists(mapDir, ec)) {
        fs::create_directories(mapDir, ec);
    }
    m_autoDetect.store(true);
    m_status = "Auto-detecting map...";
}

void VisCheckManager::PreloadAllMaps() {
    // On-demand caching is used instead of bulk loading to prevent high memory usage
}

void VisCheckManager::Shutdown() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_activeChecker.reset();
    m_mapCache.clear();
    m_mapOrder.clear();
    m_hasMap = false;
    m_currentMap.clear();
    m_status = "Shutdown";
}

std::string VisCheckManager::ResolveMapDirectory() const {
    char exePath[MAX_PATH] = { 0 };
    if (GetModuleFileNameA(nullptr, exePath, MAX_PATH) > 0) {
        fs::path p(exePath);
        fs::path maps = p.parent_path() / "maps";
        std::error_code ec;
        if (fs::exists(maps, ec)) {
            return maps.string();
        }
    }
    std::error_code ec;
    if (fs::exists("maps", ec)) return "maps";
    if (fs::exists("../maps", ec)) return "../maps";
    if (fs::exists("../../maps", ec)) return "../../maps";

    // Fallback: maps distributed by the loader/cloud in %TEMP%\maps
    {
        char tempPath[MAX_PATH] = {};
        if (GetTempPathA(MAX_PATH, tempPath) > 0) {
            fs::path tempMaps = fs::path(tempPath) / "maps";
            std::error_code ec2;
            if (fs::exists(tempMaps, ec2)) {
                return tempMaps.string();
            }
        }
    }

    return "maps";
}

std::string VisCheckManager::ReadCurrentMapName(Memory& mem, uintptr_t client) {
    if (!client) return "";

    // 0. Direct client.dll pointers (CS2 current patch)
    // 0x2228D30 contains pointer to map name (e.g. "de_ancient")
    // 0x221B008 contains pointer to map path (e.g. "maps/de_ancient.vpk")
    {
        uintptr_t ptr = mem.Read<uintptr_t>(client + 0x2228D30);
        if (ptr >= 0x10000ULL && ptr <= 0x00007FFFFFFEFFFFULL) {
            std::string s = ReadStringFromProcess(mem, ptr, 128);
            if (IsValidMapString(s)) return CleanMapName(s);
        }
        char inlineBuf[64] = { 0 };
        if (mem.ReadRaw(client + 0x2228D30, inlineBuf, sizeof(inlineBuf) - 1)) {
            std::string s(inlineBuf);
            if (IsValidMapString(s)) return CleanMapName(s);
        }
    }
    {
        uintptr_t ptr = mem.Read<uintptr_t>(client + 0x221B008);
        if (ptr >= 0x10000ULL && ptr <= 0x00007FFFFFFEFFFFULL) {
            std::string s = ReadStringFromProcess(mem, ptr, 128);
            if (IsValidMapString(s)) return CleanMapName(s);
        }
        char inlineBuf[64] = { 0 };
        if (mem.ReadRaw(client + 0x221B008, inlineBuf, sizeof(inlineBuf) - 1)) {
            std::string s(inlineBuf);
            if (IsValidMapString(s)) return CleanMapName(s);
        }
    }
    // Scan nearby pointers in client.dll data section
    for (uintptr_t off = 0x2228D00; off <= 0x2228D60; off += 8) {
        uintptr_t ptr = mem.Read<uintptr_t>(client + off);
        if (ptr >= 0x10000ULL && ptr <= 0x00007FFFFFFEFFFFULL) {
            std::string s = ReadStringFromProcess(mem, ptr, 128);
            if (IsValidMapString(s)) return CleanMapName(s);
        }
    }
    for (uintptr_t off = 0x221B000; off <= 0x221B040; off += 8) {
        uintptr_t ptr = mem.Read<uintptr_t>(client + off);
        if (ptr >= 0x10000ULL && ptr <= 0x00007FFFFFFEFFFFULL) {
            std::string s = ReadStringFromProcess(mem, ptr, 128);
            if (IsValidMapString(s)) return CleanMapName(s);
        }
    }
    // 1. Try reading from Entity 0 (C_World / worldspawn) in EntityList
    if (offset::dwEntityList) {
        uintptr_t entityList = mem.Read<uintptr_t>(client + offset::dwEntityList);
        if (entityList) {
            uintptr_t listEntry = mem.Read<uintptr_t>(entityList + 16);
            if (listEntry) {
                uintptr_t worldEntity = mem.Read<uintptr_t>(listEntry);
                if (worldEntity) {
                    uintptr_t gameScene = mem.Read<uintptr_t>(worldEntity + offset::m_pGameSceneNode);
                    if (gameScene) {
                        // Check m_modelState + 0xA8
                        uintptr_t modelState = gameScene + offset::m_modelState;
                        uintptr_t symbolPtr = mem.Read<uintptr_t>(modelState + 0xA8);
                        if (symbolPtr) {
                            std::string s = ReadStringFromProcess(mem, symbolPtr, 128);
                            if (IsValidMapString(s)) return CleanMapName(s);
                        }

                        // Check pointers in modelState
                        for (uintptr_t off = 0x18; off < 0x200; off += 8) {
                            uintptr_t cand = mem.Read<uintptr_t>(modelState + off);
                            if (cand >= 0x10000ULL && cand <= 0x00007FFFFFFEFFFFULL) {
                                std::string s = ReadStringFromProcess(mem, cand, 128);
                                if (IsValidMapString(s)) return CleanMapName(s);
                            }
                        }

                        // Check cmodel at gameScene + 0x210
                        uintptr_t modelHandle = mem.Read<uintptr_t>(gameScene + 0x210);
                        if (modelHandle) {
                            uintptr_t cmodel = mem.Read<uintptr_t>(modelHandle);
                            if (cmodel) {
                                for (uintptr_t off = 0x8; off < 0x180; off += 8) {
                                    uintptr_t p = mem.Read<uintptr_t>(cmodel + off);
                                    if (p >= 0x10000ULL && p <= 0x00007FFFFFFEFFFFULL) {
                                        std::string s = ReadStringFromProcess(mem, p, 128);
                                        if (IsValidMapString(s)) return CleanMapName(s);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // 2. Try GameRules (m_szMatchStatusMap)
    if (offset::dwGameRules) {
        uintptr_t gameRules = mem.Read<uintptr_t>(client + offset::dwGameRules);
        if (gameRules) {
            for (uintptr_t off = 0x20; off < 0x240; off += 8) {
                uintptr_t ptr = mem.Read<uintptr_t>(gameRules + off);
                if (ptr >= 0x10000ULL && ptr <= 0x00007FFFFFFEFFFFULL) {
                    std::string s = ReadStringFromProcess(mem, ptr, 64);
                    if (IsValidMapString(s)) return CleanMapName(s);
                }
                char inlineBuf[64] = { 0 };
                if (mem.ReadRaw(gameRules + off, inlineBuf, sizeof(inlineBuf) - 1)) {
                    std::string s(inlineBuf);
                    if (IsValidMapString(s)) return CleanMapName(s);
                }
            }
        }
    }

    // 3. Try GlobalVars
    if (offset::dwGlobalVars) {
        uintptr_t globalVars = mem.Read<uintptr_t>(client + offset::dwGlobalVars);
        if (globalVars) {
            const uintptr_t offsets[] = { 0x180, 0x188, 0x190, 0x1B8, 0x178, 0x1A0 };
            for (uintptr_t off : offsets) {
                uintptr_t mapPtr = mem.Read<uintptr_t>(globalVars + off);
                if (mapPtr >= 0x10000ULL && mapPtr <= 0x00007FFFFFFEFFFFULL) {
                    std::string s = ReadStringFromProcess(mem, mapPtr, 128);
                    if (IsValidMapString(s)) return CleanMapName(s);
                }
                char inlineBuf[64] = { 0 };
                if (mem.ReadRaw(globalVars + off, inlineBuf, sizeof(inlineBuf) - 1)) {
                    std::string s(inlineBuf);
                    if (IsValidMapString(s)) return CleanMapName(s);
                }
            }
        }
    }

    return "";
}

void VisCheckManager::Update(Memory& mem, uintptr_t client) {
    if (!m_autoDetect.load()) return;
    if (m_isLoading.load()) return;

    static auto lastCheck = std::chrono::steady_clock::now();
    auto now = std::chrono::steady_clock::now();
    if (std::chrono::duration_cast<std::chrono::milliseconds>(now - lastCheck).count() < 300) {
        return;
    }
    lastCheck = now;

    std::string detected = ReadCurrentMapName(mem, client);
    if (detected.empty()) {
        return;
    }

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_hasMap.load() && (detected == m_currentMap ||
            ("de_" + detected) == m_currentMap ||
            (m_currentMap.starts_with("de_") && m_currentMap.substr(3) == detected))) {
            return;
        }
    }

    std::string clean = CleanMapName(detected);

    // If already in cache, switch instantly
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_mapCache.find(clean);
        if (it != m_mapCache.end() && it->second) {
            m_activeChecker = it->second;
            m_currentMap = clean;
            m_hasMap.store(true);
            m_status = "Loaded " + clean;
            NoteMapUsedLocked(clean);
            return;
        }
        std::string alt = clean.starts_with("de_") ? clean.substr(3) : ("de_" + clean);
        it = m_mapCache.find(alt);
        if (it != m_mapCache.end() && it->second) {
            m_activeChecker = it->second;
            m_currentMap = clean;
            m_hasMap.store(true);
            m_status = "Loaded " + clean;
            NoteMapUsedLocked(clean);
            return;
        }
    }

    m_isLoading.store(true);
    std::thread([this, clean]() {
        try {
            LoadMap(clean);
        } catch (...) {}
        m_isLoading.store(false);
    }).detach();
}

bool VisCheckManager::LoadMap(const std::string& mapName) {
    std::string clean = CleanMapName(mapName);

    // 1. Check in-memory cache first (instant switch)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_mapCache.find(clean);
        if (it != m_mapCache.end() && it->second) {
            m_activeChecker = it->second;
            m_currentMap = clean;
            m_hasMap.store(true);
            m_status = "Loaded " + clean;
            NoteMapUsedLocked(clean);
            return true;
        }

        std::string alt = clean.starts_with("de_") ? clean.substr(3) : ("de_" + clean);
        it = m_mapCache.find(alt);
        if (it != m_mapCache.end() && it->second) {
            m_activeChecker = it->second;
            m_currentMap = clean;
            m_hasMap.store(true);
            m_status = "Loaded " + clean;
            NoteMapUsedLocked(clean);
            return true;
        }
    }

    // 2. Load from disk if not yet in cache
    std::string mapDir = ResolveMapDirectory();
    fs::path optPath = fs::path(mapDir) / (clean + ".opt");
    fs::path vphysPath = fs::path(mapDir) / (clean + ".vphys");

    if (!fs::exists(optPath)) {
        if (!clean.starts_with("de_")) {
            optPath = fs::path(mapDir) / ("de_" + clean + ".opt");
        } else if (clean.starts_with("de_") && clean.size() > 3) {
            optPath = fs::path(mapDir) / (clean.substr(3) + ".opt");
        }
    }

    // If .opt doesn't exist but .vphys exists, auto-convert it using VisCheckCS2 parser
    if (!fs::exists(optPath) && fs::exists(vphysPath)) {
        OptimizedGeometry geom;
        if (geom.CreateOptimizedFile(vphysPath.string(), optPath.string())) {
            // Conversion succeeded
        }
    }

    if (!fs::exists(optPath)) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_currentMap = clean;
        m_activeChecker.reset();
        m_hasMap.store(false);
        m_status = "Missing " + clean + ".opt in maps/";
        return false;
    }

    try {
        auto newChecker = std::make_shared<VisCheck>();
        if (newChecker->Load(optPath.string())) {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_activeChecker = newChecker;
            m_mapCache[clean] = newChecker;
            std::string alt = clean.starts_with("de_") ? clean.substr(3) : ("de_" + clean);
            m_mapCache[alt] = newChecker;
            NoteMapUsedLocked(clean);
            m_currentMap = clean;
            m_hasMap.store(true);
            m_status = "Loaded " + clean;
            return true;
        } else {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_currentMap = clean;
            m_activeChecker.reset();
            m_hasMap.store(false);
            m_status = "Failed to load " + optPath.filename().string();
            return false;
        }
    } catch (...) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_currentMap = clean;
        m_activeChecker.reset();
        m_hasMap.store(false);
        m_status = "Error loading " + clean;
        return false;
    }
}

std::vector<std::string> VisCheckManager::GetAvailableMaps() const {
    std::string mapDir = ResolveMapDirectory();
    std::error_code ec;
    std::vector<std::string> found;
    if (fs::exists(mapDir, ec)) {
        for (const auto& entry : fs::directory_iterator(mapDir, ec)) {
            if (!entry.is_regular_file()) continue;
            if (entry.path().extension() == ".opt") {
                found.push_back(entry.path().stem().string());
            }
        }
    }

    std::vector<std::string> uniqueMaps;
    for (const auto& name : found) {
        if (name.starts_with("de_") || name.starts_with("cs_") || name.starts_with("ar_")) {
            if (std::find(uniqueMaps.begin(), uniqueMaps.end(), name) == uniqueMaps.end()) {
                uniqueMaps.push_back(name);
            }
        } else {
            std::string deName = "de_" + name;
            bool hasDe = (std::find(found.begin(), found.end(), deName) != found.end());
            if (!hasDe) {
                if (std::find(uniqueMaps.begin(), uniqueMaps.end(), name) == uniqueMaps.end()) {
                    uniqueMaps.push_back(name);
                }
            }
        }
    }
    std::sort(uniqueMaps.begin(), uniqueMaps.end());
    return uniqueMaps;
}

void VisCheckManager::SetAutoDetect(bool enable) {
    m_autoDetect.store(enable);
    if (enable) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_status = "Auto-detecting map...";
    }
}

bool VisCheckManager::IsAutoDetect() const {
    return m_autoDetect.load();
}

bool VisCheckManager::IsVisible(const ::Vector3& start, const ::Vector3& end) {
    if (!m_hasMap.load()) {
        return false;
    }

    if (!std::isfinite(start.x) || !std::isfinite(start.y) || !std::isfinite(start.z) ||
        !std::isfinite(end.x) || !std::isfinite(end.y) || !std::isfinite(end.z)) {
        return false;
    }

    std::shared_ptr<VisCheck> checker;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        checker = m_activeChecker;
    }

    if (!checker) return false;
    try {
        return checker->IsPointVisible(Vector3(start), Vector3(end));
    } catch (...) {
        return false;
    }
}

bool VisCheckManager::IsVisibleCached(const ::Vector3& start, const ::Vector3& end, int ttlMs) {
    if (!m_hasMap.load()) {
        return false;
    }
    if (!std::isfinite(start.x) || !std::isfinite(start.y) || !std::isfinite(start.z) ||
        !std::isfinite(end.x) || !std::isfinite(end.y) || !std::isfinite(end.z)) {
        return false;
    }

    // Quantize endpoints to a ~16u grid: identical queries from ESP and chams
    // (and repeat frames while both players stand still) collapse to one key.
    auto q = [](float v) -> int {
        return static_cast<int>(std::lround(v / 16.0f));
    };
    VisKey key{ q(start.x), q(start.y), q(start.z), q(end.x), q(end.y), q(end.z) };

    const uint64_t now = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    const uint64_t ttl = static_cast<uint64_t>(ttlMs > 0 ? ttlMs : 80);

    {
        std::lock_guard<std::mutex> lock(m_visCacheMutex);
        // Drop both caches when the map changes — whichever caller sees the
        // new map first must invalidate the other's entries too, or stale
        // results from the previous map survive until TTL expiry.
        std::string curMap = GetCurrentMapName();
        if (curMap != m_visCacheMap) {
            m_visCacheMap = curMap;
            m_visCache.clear();
            m_penCache.clear();
        }
        auto it = m_visCache.find(key);
        if (it != m_visCache.end() && (now - it->second.timeMs) <= ttl) {
            return it->second.result;
        }
    }

    bool result = false;
    try {
        result = IsVisible(start, end);
    } catch (...) {
        result = false;
    }

    {
        std::lock_guard<std::mutex> lock(m_visCacheMutex);
        if (m_visCache.size() > 1024) m_visCache.clear();
        m_visCache[key] = VisEntry{ result, now };
    }
    return result;
}

bool VisCheckManager::Raycast(const ::Vector3& origin, const ::Vector3& direction, float maxDistance, float& hitDistance,
                              ::Vector3* hitNormal, int* hitMesh, unsigned long long skipMeshMask,
                              float clipEdgeMin) {
    if (!m_hasMap.load()) {
        return false;
    }

    if (!std::isfinite(origin.x) || !std::isfinite(origin.y) || !std::isfinite(origin.z) ||
        !std::isfinite(direction.x) || !std::isfinite(direction.y) || !std::isfinite(direction.z) ||
        !std::isfinite(maxDistance) || maxDistance <= 0.0f) {
        return false;
    }

    std::shared_ptr<VisCheck> checker;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        checker = m_activeChecker;
    }

    if (!checker) return false;

    Vector3 localNormal;
    Vector3* normalOut = nullptr;
    if (hitNormal) {
        normalOut = &localNormal;
    }

    int localMesh = -1;
    try {
        bool hit = checker->Raycast(Vector3(origin), Vector3(direction), maxDistance, hitDistance, normalOut, &localMesh, skipMeshMask, clipEdgeMin);
        if (hit && hitMesh) {
            *hitMesh = localMesh;
        }
        if (hit && hitNormal && normalOut) {
            // Orient the normal against the ray direction so it always faces the projectile.
            float d = normalOut->x * direction.x + normalOut->y * direction.y + normalOut->z * direction.z;
            float s = (d > 0.0f) ? -1.0f : 1.0f;
            hitNormal->x = normalOut->x * s;
            hitNormal->y = normalOut->y * s;
            hitNormal->z = normalOut->z * s;
        }
        return hit;
    } catch (...) {
        return false;
    }
}

bool VisCheckManager::GetGroundHeight(float x, float y, float rayStartZ, float maxDistance, float& groundZ) {
    ::Vector3 origin(x, y, rayStartZ);
    ::Vector3 down(0.0f, 0.0f, -1.0f);
    float hitDistance = 0.0f;
    if (!Raycast(origin, down, maxDistance, hitDistance)) {
        return false;
    }
    groundZ = rayStartZ - hitDistance;
    return true;
}

bool VisCheckManager::PredictEdge(const ::Vector3& origin, const ::Vector3& velocity, float checkDistance,
                                  std::string* debugInfo) {
    auto dbg = [&](const std::string& line) {
        if (debugInfo) {
            if (!debugInfo->empty()) *debugInfo += "\n";
            *debugInfo += line;
        }
    };

    if (!m_hasMap.load()) {
        dbg("PredictEdge: no map loaded");
        return false;
    }

    if (!std::isfinite(origin.x) || !std::isfinite(origin.y) || !std::isfinite(origin.z) ||
        !std::isfinite(velocity.x) || !std::isfinite(velocity.y) || !std::isfinite(velocity.z)) {
        dbg("PredictEdge: invalid origin/velocity");
        return false;
    }

    float speed2D = std::sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
    dbg("origin=(" + fmtFloat(origin.x) + ", " + fmtFloat(origin.y) + ", " + fmtFloat(origin.z) +
        ") vel=(" + fmtFloat(velocity.x) + ", " + fmtFloat(velocity.y) + ", " + fmtFloat(velocity.z) +
        ") speed2D=" + fmtFloat(speed2D));

    if (speed2D < 5.0f) {
        dbg("PredictEdge: not moving (speed2D < 5)");
        return false;
    }

    // Horizontal direction
    float dirX = velocity.x / speed2D;
    float dirY = velocity.y / speed2D;

    // Perpendicular for left/right samples
    float perpX = -dirY;
    float perpY = dirX;

    constexpr float playerRadius = 16.0f;
    constexpr float traceStartHeight = 72.0f; // well above the player's feet
    constexpr float traceMaxDistance = 256.0f;
    constexpr float dropThreshold = 40.0f;    // drop larger than this counts as an edge

    // Sample current ground under the player
    float currentGroundZ = 0.0f;
    bool hasCurrentGround = GetGroundHeight(origin.x, origin.y, origin.z + traceStartHeight, traceMaxDistance, currentGroundZ);
    dbg(std::string("current ground ") + (hasCurrentGround ? ("z=" + fmtFloat(currentGroundZ)) : "NO HIT"));
    if (!hasCurrentGround) {
        // We are already over a void; do not predict further.
        dbg("PredictEdge: no current ground");
        return false;
    }

    struct Sample {
        const char* name;
        float x, y;
        bool hit;
        float groundZ;
        bool unsafe;
    };

    auto evaluateSample = [&](const char* name, float x, float y) -> Sample {
        float gz = 0.0f;
        bool h = GetGroundHeight(x, y, origin.z + traceStartHeight, traceMaxDistance, gz);
        float drop = h ? (currentGroundZ - gz) : 0.0f;
        bool u = !h || (drop > dropThreshold);
        dbg(std::string("sample ") + name + " (" + fmtFloat(x) + ", " + fmtFloat(y) + "): " +
            (h ? ("groundZ=" + fmtFloat(gz) + " drop=" + fmtFloat(drop)) : "NO HIT") +
            (u ? " UNSAFE" : " safe"));
        return { name, x, y, h, gz, u };
    };

    // Sample center, left, and right ahead of the player
    float aheadX = origin.x + dirX * checkDistance;
    float aheadY = origin.y + dirY * checkDistance;

    Sample center = evaluateSample("center", aheadX, aheadY);
    Sample right  = evaluateSample("right",  aheadX + perpX * playerRadius, aheadY + perpY * playerRadius);
    Sample left   = evaluateSample("left",   aheadX - perpX * playerRadius, aheadY - perpY * playerRadius);

    // Edge detection:
    // - If the center sample finds no ground at all, jump immediately (void ahead).
    // - If the center sample finds ground but it is much lower, require at least one
    //   side sample to also be unsafe. This avoids false jumps from single-ray gaps.
    bool centerVoid = !center.hit;
    bool centerBigDrop = center.hit && (currentGroundZ - center.groundZ) > dropThreshold;
    bool edge = centerVoid || (centerBigDrop && (left.unsafe || right.unsafe));
    dbg(edge ? "PredictEdge: EDGE DETECTED" : "PredictEdge: safe");
    return edge;
}

bool VisCheckManager::CanPenetrate(const ::Vector3& start, const ::Vector3& end,
                                   VisPenetrationInfo* info) {
    VisPenetrationInfo empty{};
    auto fill = [&](const VisPenetrationInfo& v) {
        if (info) *info = v;
    };

    if (!m_hasMap.load()) { fill(empty); return false; }
    if (!std::isfinite(start.x) || !std::isfinite(start.y) || !std::isfinite(start.z) ||
        !std::isfinite(end.x) || !std::isfinite(end.y) || !std::isfinite(end.z)) {
        fill(empty); return false;
    }

    std::string map;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        map = m_currentMap;
    }

    const unsigned long long penMask = grenadesim::PenetrableMeshMaskForMap(map);
    if (!penMask) { fill(empty); return false; } // map has no separable penetrable mesh

    // Same quantized-key TTL cache as IsVisibleCached (~60ms): the aimbot
    // re-asks the same eye->bone rays every tick while tracking a target.
    auto q = [](float v) -> int { return static_cast<int>(std::lround(v / 16.0f)); };
    VisKey key{ q(start.x), q(start.y), q(start.z), q(end.x), q(end.y), q(end.z) };
    const uint64_t now = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    constexpr uint64_t TTL_MS = 60;

    {
        std::lock_guard<std::mutex> lock(m_visCacheMutex);
        std::string curMap = GetCurrentMapName();
        if (curMap != m_visCacheMap) {
            m_visCacheMap = curMap;
            m_visCache.clear();
            m_penCache.clear();
        }
        auto it = m_penCache.find(key);
        if (it != m_penCache.end() && (now - it->second.second) <= TTL_MS) {
            fill(it->second.first);
            return it->second.first.reachable;
        }
    }

    VisPenetrationInfo result{};

    ::Vector3 delta(end.x - start.x, end.y - start.y, end.z - start.z);
    const float dist = std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
    if (dist < 1.0f) { result.reachable = true; fill(result); return true; }
    const ::Vector3 dir(delta.x / dist, delta.y / dist, delta.z / dist);

    // Reuse the projectile skip mask: clip/skybox shells must not block a
    // bullet trace either (they're bounds geometry, not real walls).
    // Exception: meshes flagged penetrable must still produce hits even if
    // the projectile mask skips them (mirage bm2 = clip layer + penetrable
    // props) — un-skip penMask here only; the grenade sim keeps its mask.
    const unsigned long long skipMask = grenadesim::ProjectileSkipMaskForMap(map) & ~penMask;
    const float clipEdge = grenadesim::ProjectileClipEdgeForMap(map);

    constexpr int MAX_SURFACE_CROSSINGS = 4;  // ~2 penetrable objects
    constexpr float MAX_PEN_SPAN = 220.0f;    // total penetrated thickness budget
    constexpr float STEP_EPS = 1.5f;          // step past each crossed surface

    ::Vector3 origin = start;
    float consumed = 0.0f;
    int crossings = 0;
    float firstPen = -1.0f, lastPen = -1.0f;
    bool reachedEnd = false;

    for (int iter = 0; iter < MAX_SURFACE_CROSSINGS + 2; ++iter) {
        const float remaining = dist - consumed;
        if (remaining <= STEP_EPS) { reachedEnd = true; break; }

        float hitDist = 0.0f;
        int hitMesh = -1;
        if (!Raycast(origin, dir, remaining, hitDist, nullptr, &hitMesh, skipMask, clipEdge)) {
            reachedEnd = true;
            break;
        }

        const float absDist = consumed + hitDist;
        const bool penetrable = (hitMesh >= 0 && hitMesh < 64) &&
                                ((penMask >> hitMesh) & 1ull) != 0;
        if (!penetrable) {
            result.blockingMesh = hitMesh;
            break; // solid world geometry stops the bullet
        }

        crossings++;
        if (crossings > MAX_SURFACE_CROSSINGS) break;
        if (firstPen < 0.0f) firstPen = absDist;
        lastPen = absDist;

        const float adv = hitDist + STEP_EPS;
        consumed += adv;
        origin.x += dir.x * adv;
        origin.y += dir.y * adv;
        origin.z += dir.z * adv;
    }

    result.penetrations = crossings;
    result.penetratedDist = (firstPen >= 0.0f && lastPen >= firstPen) ? (lastPen - firstPen) : 0.0f;
    result.distance = dist;
    result.reachable = reachedEnd && crossings <= MAX_SURFACE_CROSSINGS &&
                       result.penetratedDist <= MAX_PEN_SPAN;

    {
        std::lock_guard<std::mutex> lock(m_visCacheMutex);
        if (m_penCache.size() > 512) m_penCache.clear();
        m_penCache[key] = { result, now };
    }
    fill(result);
    return result.reachable;
}

bool VisCheckManager::HasMap() const {
    return m_hasMap.load();
}

std::string VisCheckManager::GetCurrentMapName() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_currentMap;
}

std::string VisCheckManager::GetMapStatus() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_status;
}

} // namespace vischeck

bool VisCheck_IsVisible(const Vector3& start, const Vector3& end) {
    return vischeck::VisCheckManager::Get().IsVisible(start, end);
}

bool VisCheck_IsVisibleCached(const Vector3& start, const Vector3& end, int ttlMs) {
    return vischeck::VisCheckManager::Get().IsVisibleCached(start, end, ttlMs);
}

bool VisCheck_CanPenetrate(const Vector3& start, const Vector3& end,
                           vischeck::VisPenetrationInfo* info) {
    return vischeck::VisCheckManager::Get().CanPenetrate(start, end, info);
}

bool VisCheck_HasMap() {
    return vischeck::VisCheckManager::Get().HasMap();
}

void VisCheck_Update(Memory& mem, uintptr_t client) {
    vischeck::VisCheckManager::Get().Update(mem, client);
}

std::string VisCheck_GetStatus() {
    return vischeck::VisCheckManager::Get().GetMapStatus();
}

bool VisCheck_ForceMap(const std::string& mapName) {
    return vischeck::VisCheckManager::Get().LoadMap(mapName);
}

std::vector<std::string> VisCheck_GetAvailableMaps() {
    return vischeck::VisCheckManager::Get().GetAvailableMaps();
}

std::string VisCheck_GetCurrentMap() {
    return vischeck::VisCheckManager::Get().GetCurrentMapName();
}

void VisCheck_SetAutoDetect(bool enable) {
    vischeck::VisCheckManager::Get().SetAutoDetect(enable);
}

bool VisCheck_IsAutoDetect() {
    return vischeck::VisCheckManager::Get().IsAutoDetect();
}

void VisCheck_PreloadAllMaps() {
    vischeck::VisCheckManager::Get().PreloadAllMaps();
}

bool VisCheck_Raycast(const Vector3& origin, const Vector3& direction, float maxDistance, float& hitDistance,
                      Vector3* hitNormal, int* hitMesh, unsigned long long skipMeshMask,
                      float clipEdgeMin) {
    return vischeck::VisCheckManager::Get().Raycast(origin, direction, maxDistance, hitDistance, hitNormal, hitMesh, skipMeshMask, clipEdgeMin);
}

bool VisCheck_GetGroundHeight(float x, float y, float rayStartZ, float maxDistance, float& groundZ) {
    return vischeck::VisCheckManager::Get().GetGroundHeight(x, y, rayStartZ, maxDistance, groundZ);
}

bool VisCheck_PredictEdge(const Vector3& origin, const Vector3& velocity, float checkDistance,
                          std::string* debugInfo) {
    return vischeck::VisCheckManager::Get().PredictEdge(origin, velocity, checkDistance, debugInfo);
}

namespace {
    // Chest damage per weapon ID (cs/weapon_index.h). Shotguns/LMGs fall back
    // to the default — pellet weapons rarely matter for wallbangs anyway.
    float WeaponBaseDamage(uint16_t id)
    {
        switch (id) {
        case 1:  return 53.f;  // deagle
        case 2:  return 36.f;  // dual berettas
        case 3:  return 26.f;  // five-seven
        case 4:  return 30.f;  // glock
        case 32: return 35.f;  // hkp2000
        case 36: return 38.f;  // p250
        case 30: return 33.f;  // tec-9
        case 61: return 35.f;  // usp-s
        case 63: return 31.f;  // cz75-a
        case 64: return 90.f;  // revolver (r8)
        case 17: return 29.f;  // mac-10
        case 19: return 26.f;  // p90
        case 23: return 30.f;  // mp5-sd
        case 24: return 35.f;  // ump-45
        case 26: return 27.f;  // pp-bizon
        case 33: return 29.f;  // mp7
        case 34: return 26.f;  // mp9
        case 7:  return 36.f;  // ak-47
        case 8:  return 28.f;  // aug
        case 10: return 30.f;  // famas
        case 13: return 30.f;  // galil ar
        case 16: return 33.f;  // m4a4
        case 60: return 38.f;  // m4a1-s
        case 39: return 30.f;  // sg 553
        case 9:  return 115.f; // awp
        case 11: return 80.f;  // g3sg1
        case 38: return 80.f;  // scar-20
        case 40: return 85.f;  // ssg 08
        case 14: return 32.f;  // m249
        case 28: return 32.f;  // negev
        default: return 30.f;
        }
    }
}

float VisCheck_EstimateDamage(uint16_t weaponId, const vischeck::VisPenetrationInfo& info)
{
    const float base = WeaponBaseDamage(weaponId);
    // Mild range falloff: full damage to ~400u, ~70% at extreme range.
    const float falloff = 1.0f - 0.30f * std::clamp((info.distance - 400.0f) / 2600.0f, 0.0f, 1.0f);
    // Per-crossing retention ~0.68 (wood/metal hulls average — real concrete
    // or thick metal does worse, so this errs on the optimistic side),
    // scaled down by total penetrated thickness.
    const float thick = std::clamp(1.0f - info.penetratedDist / 500.0f, 0.55f, 1.0f);
    const float surface = std::pow(0.68f, static_cast<float>(info.penetrations)) * thick;
    return base * falloff * surface;
}

float VisCheck_EstimateHitDamage(uint16_t weaponId, const Vector3& start, const Vector3& end,
                                 vischeck::VisPenetrationInfo* info)
{
    vischeck::VisPenetrationInfo pinfo;
    if (!vischeck::VisCheckManager::Get().CanPenetrate(start, end, &pinfo)) {
        if (info) *info = pinfo;
        return 0.0f;
    }
    if (pinfo.penetrations <= 0) {
        if (info) *info = pinfo;
        return 0.0f;
    }
    if (info) *info = pinfo;
    return VisCheck_EstimateDamage(weaponId, pinfo);
}
