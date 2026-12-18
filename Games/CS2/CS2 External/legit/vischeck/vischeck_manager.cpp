#include "vischeck_manager.h"
#include "../../cs/offsets/offsets.h"
#include <filesystem>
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
    if (lower == "ancient" || lower == "anubis" || lower == "mirage" || lower == "nuke" ||
        lower == "dust2" || lower == "inferno" || lower == "vertigo" || lower == "overpass" || lower == "cache") {
        return "de_" + lower;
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
        lower == "cache") {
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
            return;
        }
        std::string alt = clean.starts_with("de_") ? clean.substr(3) : ("de_" + clean);
        it = m_mapCache.find(alt);
        if (it != m_mapCache.end() && it->second) {
            m_activeChecker = it->second;
            m_currentMap = clean;
            m_hasMap.store(true);
            m_status = "Loaded " + clean;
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
            return true;
        }

        std::string alt = clean.starts_with("de_") ? clean.substr(3) : ("de_" + clean);
        it = m_mapCache.find(alt);
        if (it != m_mapCache.end() && it->second) {
            m_activeChecker = it->second;
            m_currentMap = clean;
            m_hasMap.store(true);
            m_status = "Loaded " + clean;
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

bool VisCheckManager::Raycast(const ::Vector3& origin, const ::Vector3& direction, float maxDistance, float& hitDistance) {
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
    try {
        return checker->Raycast(Vector3(origin), Vector3(direction), maxDistance, hitDistance, nullptr);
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

bool VisCheck_Raycast(const Vector3& origin, const Vector3& direction, float maxDistance, float& hitDistance) {
    return vischeck::VisCheckManager::Get().Raycast(origin, direction, maxDistance, hitDistance);
}

bool VisCheck_GetGroundHeight(float x, float y, float rayStartZ, float maxDistance, float& groundZ) {
    return vischeck::VisCheckManager::Get().GetGroundHeight(x, y, rayStartZ, maxDistance, groundZ);
}

bool VisCheck_PredictEdge(const Vector3& origin, const Vector3& velocity, float checkDistance,
                          std::string* debugInfo) {
    return vischeck::VisCheckManager::Get().PredictEdge(origin, velocity, checkDistance, debugInfo);
}
