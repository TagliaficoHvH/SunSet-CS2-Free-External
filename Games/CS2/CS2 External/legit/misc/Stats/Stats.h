#pragma once
#include <Windows.h>
#include <cstdint>
#include <atomic>
#include <thread>
#include "../../../cs/memory/memory.h"
#include "../../../cs/settings/Settings.h"

// ==================== ESTRUCTURAS ====================
struct PlayerStats {
    bool  valid = false;
    // Combate
    int   kills = 0;
    int   deaths = 0;
    int   assists = 0;
    float kd = 0.f;
    // Daño
    int   damage = 0;
    int   utilityDamage = 0;
    int   hsKills = 0;
    float hsPercent = 0.f;
    // Utilidad
    int   enemiesFlashed = 0;
    int   objectives = 0;   // plantas + defusas
    // Economy / tiempo
    int   cashEarned = 0;
    int   liveTime = 0;   // segundos acumulados vivo
    // Partidas
    int   matchesPlayed = 0; // total partidas jugadas
};
// ==================== API PUBLICA ====================
void Stats_Thread(Memory& mem, uintptr_t client);
void Stats_Init(Memory& mem, uintptr_t client);
void Stats_Shutdown();
bool Stats_Read(Memory& mem, uintptr_t client, PlayerStats& out);

// ==================== UI ACCESS FUNCTIONS ====================
// Thread-safe access to stats for UI rendering
bool Stats_GetGlobalStats(PlayerStats& out);  // Cumulative stats across sessions
bool Stats_GetSessionStats(PlayerStats& out); // Current match stats only

// ==================== CLOUD PERSISTENCE ====================
bool Stats_FetchFromCloud();
bool Stats_SyncToCloud();
void Stats_FetchFromCloud_Async();
void Stats_SyncToCloud_Async();

// Deprecated local file stubs (now mapped to cloud)
inline void SaveStatsToFile_External() { Stats_SyncToCloud_Async(); }
inline void LoadStatsFromFile_External() { Stats_FetchFromCloud_Async(); }