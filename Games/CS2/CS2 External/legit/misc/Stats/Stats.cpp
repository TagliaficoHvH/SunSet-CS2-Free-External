#include "Stats.h"
#include "../../../cs/offsets/offsets.h"
#include "../../../cs/settings/Theme.h"
#include "../../../cs/json.hpp"

#include <Windows.h>
#include <iostream>
#include <iomanip>
#include <chrono>
#include <thread>
#include <atomic>
#include <string>
#include <cstdio>
#include <mutex>
#include <shlobj.h>
#include <algorithm>
#include <sstream>
#include <vector>
#include <fstream>

// ==================== HELPERS ====================

inline bool IsInGame(Memory& mem, uintptr_t client) {
    uintptr_t localPlayer = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
    if (!localPlayer) return false;
    int team = mem.Read<int>(localPlayer + offset::m_iTeamNum);
    return (team == 2 || team == 3);
}

// ==================== ESTADO INTERNO ====================
static std::thread       g_StatsThread;
static std::atomic<bool> g_Running{ false };
static std::atomic<bool> g_SyncInProgress{ false };

static Memory* g_Mem = nullptr;
static uintptr_t g_Client = 0;

// Global state (accessible from public functions)
std::mutex        g_StatsMutex;
PlayerStats g_GlobalStats;    // Cumulative, persisted locally
PlayerStats g_SessionStats;   // Current match only

// Match state tracking
static bool g_WasInGame = false;          // Previous frame's game state
static PlayerStats g_MatchEntryStats;    // CS2 stats at match entry for session calculation
static PlayerStats g_PreviousFrameStats; // Previous frame's stats for delta calculation

// ==================== LOCAL PERSISTENCE ====================
// Stats are stored in %APPDATA%\SunSet\cs2_stats.json so they survive
// between sessions without any server.

static std::string GetStatsFilePath()
{
    char appdata[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathA(nullptr, CSIDL_APPDATA, nullptr, 0, appdata)))
    {
        const std::string dir = std::string(appdata) + "\\SunSet";
        CreateDirectoryA(dir.c_str(), nullptr);
        return dir + "\\cs2_stats.json";
    }
    return "cs2_stats.json";
}

static void StatsToJson(const PlayerStats& s, nlohmann::json& j)
{
    j["kills"]            = s.kills;
    j["deaths"]           = s.deaths;
    j["assists"]          = s.assists;
    j["kd"]               = s.kd;
    j["damage"]           = s.damage;
    j["utility_damage"]   = s.utilityDamage;
    j["hs_kills"]         = s.hsKills;
    j["hs_percent"]       = s.hsPercent;
    j["enemies_flashed"]  = s.enemiesFlashed;
    j["objectives"]       = s.objectives;
    j["cash_earned"]      = s.cashEarned;
    j["live_time"]        = s.liveTime;
    j["matches_played"]   = s.matchesPlayed;
}

static bool JsonToStats(const nlohmann::json& j, PlayerStats& s)
{
    try {
        if (!j.is_object()) return false;
        s.kills           = j.value("kills", 0);
        s.deaths          = j.value("deaths", 0);
        s.assists         = j.value("assists", 0);
        s.damage          = j.value("damage", 0);
        s.utilityDamage   = j.value("utility_damage", 0);
        s.hsKills         = j.value("hs_kills", 0);
        s.enemiesFlashed  = j.value("enemies_flashed", 0);
        s.objectives      = j.value("objectives", 0);
        s.cashEarned      = j.value("cash_earned", 0);
        s.liveTime        = j.value("live_time", 0);
        s.matchesPlayed   = j.value("matches_played", 0);

        if (j.contains("kd") && j["kd"].is_number())
            s.kd = j["kd"].get<float>();
        else
            s.kd = (s.deaths > 0)
                ? static_cast<float>(s.kills) / static_cast<float>(s.deaths)
                : static_cast<float>(s.kills);

        if (j.contains("hs_percent") && j["hs_percent"].is_number())
            s.hsPercent = j["hs_percent"].get<float>();
        else
            s.hsPercent = (s.kills > 0)
                ? (static_cast<float>(s.hsKills) / static_cast<float>(s.kills)) * 100.0f
                : 0.0f;

        s.valid = true;
        return true;
    } catch (...) {
        return false;
    }
}

// --------------------------------------------------------
// Hilo principal de stats
// --------------------------------------------------------
static void StatsLoop() {
    auto lastSyncTime = std::chrono::steady_clock::now();
    constexpr auto SYNC_INTERVAL = std::chrono::seconds(60);

    while (g_Running.load()) {
        bool currentlyInGame = false;
        PlayerStats currentStats;
        
        if (g_Mem && g_Client) {
            currentlyInGame = IsInGame(*g_Mem, g_Client);
            
            if (currentlyInGame) {
                if (Stats_Read(*g_Mem, g_Client, currentStats)) {
                    std::lock_guard<std::mutex> lock(g_StatsMutex);
                    
                    // Check for match state changes
                    if (!g_WasInGame) {
                        // Just entered a match - record entry stats for session calculation
                        g_MatchEntryStats = currentStats;
                        g_PreviousFrameStats = currentStats;
                        g_WasInGame = true;
                    }
                    
                    // Calculate delta from previous frame (detect changes in this frame)
                    int deltaKills = currentStats.kills - g_PreviousFrameStats.kills;
                    int deltaDeaths = currentStats.deaths - g_PreviousFrameStats.deaths;
                    int deltaAssists = currentStats.assists - g_PreviousFrameStats.assists;
                    int deltaDamage = currentStats.damage - g_PreviousFrameStats.damage;
                    int deltaUtilityDamage = currentStats.utilityDamage - g_PreviousFrameStats.utilityDamage;
                    int deltaHsKills = currentStats.hsKills - g_PreviousFrameStats.hsKills;
                    int deltaEnemiesFlashed = currentStats.enemiesFlashed - g_PreviousFrameStats.enemiesFlashed;
                    int deltaObjectives = currentStats.objectives - g_PreviousFrameStats.objectives;
                    int deltaCashEarned = currentStats.cashEarned - g_PreviousFrameStats.cashEarned;
                    int deltaLiveTime = currentStats.liveTime - g_PreviousFrameStats.liveTime;
                    
                    // Add positive deltas to global stats (accumulate across matches)
                    if (deltaKills > 0) g_GlobalStats.kills += deltaKills;
                    if (deltaDeaths > 0) g_GlobalStats.deaths += deltaDeaths;
                    if (deltaAssists > 0) g_GlobalStats.assists += deltaAssists;
                    if (deltaDamage > 0) g_GlobalStats.damage += deltaDamage;
                    if (deltaUtilityDamage > 0) g_GlobalStats.utilityDamage += deltaUtilityDamage;
                    if (deltaHsKills > 0) g_GlobalStats.hsKills += deltaHsKills;
                    if (deltaEnemiesFlashed > 0) g_GlobalStats.enemiesFlashed += deltaEnemiesFlashed;
                    if (deltaObjectives > 0) g_GlobalStats.objectives += deltaObjectives;
                    if (deltaCashEarned > 0) g_GlobalStats.cashEarned += deltaCashEarned;
                    if (deltaLiveTime > 0) g_GlobalStats.liveTime += deltaLiveTime;
                    
                    // Calculate derived stats for global
                    g_GlobalStats.kd = (g_GlobalStats.deaths > 0)
                        ? static_cast<float>(g_GlobalStats.kills) / static_cast<float>(g_GlobalStats.deaths)
                        : static_cast<float>(g_GlobalStats.kills);
                    
                    g_GlobalStats.hsPercent = (g_GlobalStats.kills > 0)
                        ? (static_cast<float>(g_GlobalStats.hsKills) / static_cast<float>(g_GlobalStats.kills)) * 100.0f
                        : 0.0f;
                    
                    g_GlobalStats.valid = true;
                    
                    // Calculate session stats: current - matchEntry (current match only)
                    g_SessionStats.kills = (std::max)(0, currentStats.kills - g_MatchEntryStats.kills);
                    g_SessionStats.deaths = (std::max)(0, currentStats.deaths - g_MatchEntryStats.deaths);
                    g_SessionStats.assists = (std::max)(0, currentStats.assists - g_MatchEntryStats.assists);
                    g_SessionStats.damage = (std::max)(0, currentStats.damage - g_MatchEntryStats.damage);
                    g_SessionStats.utilityDamage = (std::max)(0, currentStats.utilityDamage - g_MatchEntryStats.utilityDamage);
                    g_SessionStats.hsKills = (std::max)(0, currentStats.hsKills - g_MatchEntryStats.hsKills);
                    g_SessionStats.enemiesFlashed = (std::max)(0, currentStats.enemiesFlashed - g_MatchEntryStats.enemiesFlashed);
                    g_SessionStats.objectives = (std::max)(0, currentStats.objectives - g_MatchEntryStats.objectives);
                    g_SessionStats.cashEarned = (std::max)(0, currentStats.cashEarned - g_MatchEntryStats.cashEarned);
                    g_SessionStats.liveTime = (std::max)(0, currentStats.liveTime - g_MatchEntryStats.liveTime);
                    
                    // Calculate derived stats for session
                    g_SessionStats.kd = (g_SessionStats.deaths > 0)
                        ? static_cast<float>(g_SessionStats.kills) / static_cast<float>(g_SessionStats.deaths)
                        : static_cast<float>(g_SessionStats.kills);
                    
                    g_SessionStats.hsPercent = (g_SessionStats.kills > 0)
                        ? (static_cast<float>(g_SessionStats.hsKills) / static_cast<float>(g_SessionStats.kills)) * 100.0f
                        : 0.0f;
                    
                    g_SessionStats.valid = true;
                    
                    // Store current stats for next delta calculation
                    g_PreviousFrameStats = currentStats;
                }
            } else {
                // Not in game
                std::lock_guard<std::mutex> lock(g_StatsMutex);
                
                if (g_WasInGame) {
                    // Just left a match - increment matches played and persist stats
                    g_GlobalStats.matchesPlayed++;
                    Stats_SyncToCloud_Async();

                    g_SessionStats = PlayerStats{};
                    g_MatchEntryStats = PlayerStats{};
                    g_PreviousFrameStats = PlayerStats{};
                    g_WasInGame = false;
                }
                
                g_SessionStats.valid = false;
            }
        }
        
        // Periodic persist (every 60 seconds while playing)
        auto now = std::chrono::steady_clock::now();
        if (now - lastSyncTime >= SYNC_INTERVAL) {
            if (currentlyInGame) {
                Stats_SyncToCloud_Async();
            }
            lastSyncTime = now;
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(800));
    }
}

// ================================================================
//  LOCAL PERSISTENCE API (kept under the old "cloud" names)
// ================================================================
bool Stats_FetchFromCloud()
{
    const std::string path = GetStatsFilePath();
    std::ifstream f(path);
    if (!f.is_open()) return false;

    try {
        nlohmann::json j;
        f >> j;

        PlayerStats loaded{};
        if (!JsonToStats(j, loaded)) return false;

        std::lock_guard<std::mutex> lock(g_StatsMutex);
        g_GlobalStats = loaded;
        return true;
    } catch (...) {
        return false;
    }
}

bool Stats_SyncToCloud()
{
    PlayerStats snap;
    {
        std::lock_guard<std::mutex> lock(g_StatsMutex);
        if (!g_GlobalStats.valid) return false;
        snap = g_GlobalStats;
    }

    nlohmann::json j;
    StatsToJson(snap, j);

    const std::string path = GetStatsFilePath();
    const std::string tmpPath = path + ".tmp";
    {
        std::ofstream f(tmpPath, std::ios::out | std::ios::trunc);
        if (!f.is_open()) return false;
        f << j.dump(4);
    }

    if (!MoveFileExA(tmpPath.c_str(), path.c_str(),
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED))
    {
        DeleteFileA(tmpPath.c_str());
        return false;
    }
    return true;
}

void Stats_FetchFromCloud_Async()
{
    std::thread([]() {
        Stats_FetchFromCloud();
    }).detach();
}

void Stats_SyncToCloud_Async()
{
    if (g_SyncInProgress.exchange(true)) return;
    std::thread([]() {
        Stats_SyncToCloud();
        g_SyncInProgress.store(false);
    }).detach();
}

// ================================================================
//  IMPLEMENTACION PUBLICA
// ================================================================

bool Stats_Read(Memory& mem, uintptr_t client, PlayerStats& out) {
    out = PlayerStats{};
    if (!IsInGame(mem, client)) return false;

    uintptr_t controller = mem.Read<uintptr_t>(client + offset::dwLocalPlayerController);
    if (!controller) return false;

    uintptr_t ats = mem.Read<uintptr_t>(controller + offset::m_pActionTrackingServices);
    if (!ats) return false;

    // m_matchStats es un struct embebido (no puntero), offset directo
    uintptr_t ms = ats + offset::m_matchStats;

    // ---- Lectura raw desde el juego ----
    out.kills = mem.Read<int>(ms + offset::m_iKills);
    out.deaths = mem.Read<int>(ms + offset::m_iDeaths);
    out.assists = mem.Read<int>(ms + offset::m_iAssists);
    out.damage = mem.Read<int>(ms + offset::m_iDamage);
    out.hsKills = mem.Read<int>(ms + offset::m_iHeadShotKills);
    out.utilityDamage = mem.Read<int>(ms + offset::m_iUtilityDamage);
    out.enemiesFlashed = mem.Read<int>(ms + offset::m_iEnemiesFlashed);
    out.objectives = mem.Read<int>(ms + offset::m_iObjective);
    out.cashEarned = mem.Read<int>(ms + offset::m_iCashEarned);
    out.liveTime = mem.Read<int>(ms + offset::m_iLiveTime);

    // ---- Calculos derivados ----
    out.kd = (out.deaths > 0)
        ? static_cast<float>(out.kills) / static_cast<float>(out.deaths)
        : static_cast<float>(out.kills);

    out.hsPercent = (out.kills > 0)
        ? (static_cast<float>(out.hsKills) / static_cast<float>(out.kills)) * 100.0f
        : 0.0f;

    out.valid = true;
    return true;
}

void Stats_Init(Memory& mem, uintptr_t client) {
    if (g_Running.load()) return;

    g_Mem = &mem;
    g_Client = client;

    // Load persisted stats from local file
    Stats_FetchFromCloud_Async();

    g_Running.store(true);
    g_StatsThread = std::thread(StatsLoop);
}

void Stats_Shutdown() {
    g_Running.store(false);
    if (g_StatsThread.joinable()) {
        g_StatsThread.join();
    }
    // Final persist to local file
    Stats_SyncToCloud();
}

void Stats_Thread(Memory& mem, uintptr_t client) {
    Stats_Init(mem, client);
}

// ==================== PUBLIC UI ACCESS FUNCTIONS ====================
bool Stats_GetGlobalStats(PlayerStats& out) {
    std::lock_guard<std::mutex> lock(g_StatsMutex);
    out = g_GlobalStats;
    return out.valid;
}

bool Stats_GetSessionStats(PlayerStats& out) {
    std::lock_guard<std::mutex> lock(g_StatsMutex);
    out = g_SessionStats;
    return out.valid;
}
