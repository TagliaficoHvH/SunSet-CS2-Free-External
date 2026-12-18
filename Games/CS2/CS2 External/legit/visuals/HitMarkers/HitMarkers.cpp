#include "HitMarkers.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#include <Windows.h>

#include "../../../ImGui/imgui.h"
#include "../../../cs/offsets/offsets.h"
#include "../../../cs/vectors/vector.h"
#include "../../../cs/bone.hpp"
#include "../../misc/HitSound/HitSound.h"

namespace {
    constexpr float DEG2RAD = 3.14159265f / 180.0f;

    struct MarkerEvent {
        std::chrono::steady_clock::time_point time; // thread-safe spawn time
        Vector3     worldPos;    // for world hit marker / damage number
        int         damage;
        bool        headshot;
        bool        kill;
    };

    std::mutex                g_eventMutex;
    std::vector<MarkerEvent>  g_events;

    struct EnemyHpCache {
        int  lastHealth = -1;
        bool seen = false;
        std::chrono::steady_clock::time_point lastDamageTime;
        int totalDamageThisFrame = 0;
        int framesSinceLastDamage = 0;
        bool wasOnGround = false;
    };
    EnemyHpCache g_hpCache[256]; // by player index

    int g_prevLocalShotsFired = 0;
    bool g_localFiredRecently = false;
    std::chrono::steady_clock::time_point g_lastFireTime;
    
    // Hit detection configuration
    struct HitDetectionConfig {
        int minDamageThreshold = 1;        // Minimum damage to count as a hit
        int maxDamageThreshold = 200;      // Maximum damage to count as a hit
        int fallDamageThreshold = 5;      // Damage below this might be environmental
        int consecutiveSmallDamageLimit = 10; // Too many small damages = environmental
        int damageWindowMs = 200;         // Time window for consecutive damage check
        int fireWindowMs = 500;           // Time window after firing to count hits
    } hitConfig;

    inline ImU32 ToCol(const RGBs& c, float a = 1.0f) {
        return IM_COL32((int)(c.r * 255.0f), (int)(c.g * 255.0f), (int)(c.b * 255.0f), (int)(a * 255.0f));
    }
}

namespace HitMarkers {

void HandleHitDetector(Memory& mem, std::uintptr_t client) {
    using namespace std::chrono_literals;

    while (true) {
        auto& s = g_Settings.hitMarkers;

        if (!s.enabled) {
            for (auto& e : g_hpCache) e.seen = false;
            std::this_thread::sleep_for(100ms);
            continue;
        }

        if (offset::dwLocalPlayerPawn == 0 || offset::dwEntityList == 0) {
            std::this_thread::sleep_for(100ms);
            continue;
        }

        const uintptr_t localPawn = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
        
        if (!localPawn) {
            std::this_thread::sleep_for(100ms);
            continue;
        }
        
        const int localTeam = mem.Read<int>(localPawn + offset::m_iTeamNum);
        
        if (localTeam != 2 && localTeam != 3) {
            std::this_thread::sleep_for(50ms);
            continue;
        }
        
        // Track local player firing using m_iShotsFired
        const int currentShotsFired = mem.Read<int>(localPawn + offset::m_iShotsFired);
        if (currentShotsFired > g_prevLocalShotsFired) {
            g_lastFireTime = std::chrono::steady_clock::now();
            g_localFiredRecently = true;
        }
        g_prevLocalShotsFired = currentShotsFired;
        
        // Check if we're still within the firing window
        auto timeSinceFire = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - g_lastFireTime).count();
        if (timeSinceFire > hitConfig.fireWindowMs) {
            g_localFiredRecently = false;
        }

        const uintptr_t entityList = mem.Read<uintptr_t>(client + offset::dwEntityList);
        if (!entityList) { 
            std::this_thread::sleep_for(50ms); 
            continue;
        }

        // Use the EXACT same method as ESP (which works!)
        // ESP iterates: playerIndex = 1 to 65 (64 entities total)
        // Stride: 0x70 (not 120), direct pawn access (no controller)
        for (int playerIndex = 1; playerIndex < 65; ++playerIndex) {
            uintptr_t listenentry = mem.Read<uintptr_t>(entityList + (8 * (playerIndex & 0x7FFF) >> 9) + 16);
            if (!listenentry) { g_hpCache[playerIndex].seen = false; continue; }

            uintptr_t player = mem.Read<uintptr_t>(listenentry + 0x70 * (playerIndex & 0x1FF));
            if (!player) { g_hpCache[playerIndex].seen = false; continue; }

            // Check team
            int playerTeam = mem.Read<int>(player + offset::m_iTeamNum);
            if (playerTeam == localTeam) { g_hpCache[playerIndex].seen = false; continue; }

            // Get pawn from player handle
            uint32_t playerPawn = mem.Read<uint32_t>(player + offset::m_hPlayerPawn);
            uintptr_t listenentry2 = mem.Read<uintptr_t>(entityList + 0x8 * ((playerPawn & 0x7FF) >> 9) + 16);
            if (!listenentry2) { g_hpCache[playerIndex].seen = false; continue; }

            uintptr_t pawn = mem.Read<uintptr_t>(listenentry2 + 0x70 * (playerPawn & 0x1FF));
            if (!pawn || pawn == localPawn) { g_hpCache[playerIndex].seen = false; continue; }

            const int hp = mem.Read<int>(pawn + offset::m_iHealth);
            
            // HP validation
            if (hp < 0 || hp > 100) {
                g_hpCache[playerIndex].seen = false;
                continue;
            }
            
            auto& cache = g_hpCache[playerIndex];

            if (!cache.seen) {
                cache.lastHealth = hp;
                cache.seen = true;
                continue;
            }

            // PERMISSIVE HIT DETECTION: Just detect health changes with minimal filtering
            if (hp < cache.lastHealth) {
                int dmg = cache.lastHealth - hp;

                // Basic validation: damage must be reasonable
                if (dmg < hitConfig.minDamageThreshold || dmg > hitConfig.maxDamageThreshold) {
                    cache.lastHealth = hp;
                    continue;
                }

                // ULTRA PERMISSIVE: Count ANY damage above threshold as a hit
                // Only filter: impossible values, repeated tiny damage (environmental)
                
                // Simple environmental filter: skip if getting many tiny damages rapidly
                if (dmg < hitConfig.fallDamageThreshold) {
                    auto now = std::chrono::steady_clock::now();
                    auto timeSinceLastDmg = std::chrono::duration_cast<std::chrono::milliseconds>(
                        now - cache.lastDamageTime).count();
                    
                    if (timeSinceLastDmg < hitConfig.damageWindowMs) {
                        cache.framesSinceLastDamage++;
                        if (cache.framesSinceLastDamage > hitConfig.consecutiveSmallDamageLimit) {
                            // Environmental damage pattern detected, skip only this one
                            cache.lastHealth = hp;
                            continue;
                        }
                    } else {
                        cache.framesSinceLastDamage = 1;
                    }
                    cache.lastDamageTime = now;
                } else {
                    // Reset counter on significant damage
                    cache.framesSinceLastDamage = 0;
                }
                
                // Only count hits if we recently fired (attacker verification)
                if (!g_localFiredRecently) {
                    cache.lastHealth = hp;
                    continue;
                }
                
                // Get enemy position for visual marker (use m_vOldOrigin like ESP)
                Vector3 worldPos = mem.Read<Vector3>(pawn + offset::m_vOldOrigin);
                worldPos.z += 65.0f; // Approximate head height

                // Simple headshot detection based on damage
                bool isHeadshot = (dmg >= 30); // Any significant damage could be headshot
                if (hp <= 0 && dmg >= 50) isHeadshot = true; // Kill with decent damage = likely headshot

                MarkerEvent ev;
                ev.time     = std::chrono::steady_clock::now();
                ev.worldPos = worldPos;
                ev.damage   = dmg;
                ev.kill     = (hp <= 0);
                ev.headshot = isHeadshot;

                {
                    std::lock_guard<std::mutex> lk(g_eventMutex);
                    g_events.push_back(ev);
                    if (g_events.size() > 64) g_events.erase(g_events.begin());
                }

                // ---- Play sounds ----
                if (g_Settings.hitSound.hitSoundEnabled && !ev.kill)
                    PlayHitSound(g_Settings.hitSound.hitSoundIndex);
                if (g_Settings.hitSound.killSoundEnabled && ev.kill)
                    PlayKillSound(g_Settings.hitSound.killSoundIndex);

            }

            cache.lastHealth = hp;
        }

        std::this_thread::sleep_for(16ms); // ~60 FPS tick rate
    }
}

void Render(Memory& mem, std::uintptr_t client) {
    auto& s = g_Settings.hitMarkers;
    if (!s.enabled) return;

    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    auto now = std::chrono::steady_clock::now();

    view_matrix_t viewMatrix{};
    if (offset::dwViewMatrix)
        viewMatrix = mem.Read<view_matrix_t>(client + offset::dwViewMatrix);

    std::vector<MarkerEvent> copy;
    {
        std::lock_guard<std::mutex> lk(g_eventMutex);
        // GC expired - use steady_clock age
        const float lifetime = (std::max)(s.duration, s.numberDuration);
        g_events.erase(std::remove_if(g_events.begin(), g_events.end(),
            [&](const MarkerEvent& e){
                float age = std::chrono::duration<float>(now - e.time).count();
                return age > lifetime;
            }), g_events.end());
        copy = g_events;
    }

    const ImVec2 cs(g_Settings.screen.width * 0.5f, g_Settings.screen.height * 0.5f);

    for (const auto& e : copy) {
        const float age = std::chrono::duration<float>(now - e.time).count();

        // ---- Hit marker (X) ----
        if (age <= s.duration) {
            const float t = age / s.duration;
            const float alpha = (std::max)(0.0f, 1.0f - t);
            RGBs c = e.kill ? s.killColor : (e.headshot ? s.headshotColor : s.color);
            ImU32 col = ToCol(c, alpha);

            ImVec2 anchor = cs;
            if (s.worldHitMarker && e.worldPos.IsValid()) {
                Vector3 sp = e.worldPos.WTS(viewMatrix);
                if (sp.z > 0.01f) anchor = ImVec2(sp.x, sp.y);
            }

            const float size = s.size;
            const float gap  = s.gap;
            dl->AddLine(ImVec2(anchor.x - size - gap, anchor.y - size - gap),
                        ImVec2(anchor.x - gap,        anchor.y - gap),        col, s.thickness);
            dl->AddLine(ImVec2(anchor.x + gap,        anchor.y - gap),
                        ImVec2(anchor.x + size + gap, anchor.y - size - gap), col, s.thickness);
            dl->AddLine(ImVec2(anchor.x - size - gap, anchor.y + size + gap),
                        ImVec2(anchor.x - gap,        anchor.y + gap),        col, s.thickness);
            dl->AddLine(ImVec2(anchor.x + gap,        anchor.y + gap),
                        ImVec2(anchor.x + size + gap, anchor.y + size + gap), col, s.thickness);
        }

        // ---- Damage number ----
        if (s.damageNumbers && age <= s.numberDuration && e.worldPos.IsValid()) {
            Vector3 sp = e.worldPos.WTS(viewMatrix);
            if (sp.z > 0.01f) {
                const float t = age / s.numberDuration;
                const float alpha = (std::max)(0.0f, 1.0f - t);
                const float rise = age * s.numberRiseSpeed;

                char buf[24];
                snprintf(buf, sizeof(buf), e.kill ? "-%d KILL" : "-%d", e.damage);

                RGBs c = e.kill ? s.killColor : (e.headshot ? s.headshotColor : s.damageNumberColor);
                ImU32 col = ToCol(c, alpha);
                ImU32 shadow = IM_COL32(0, 0, 0, (int)(180 * alpha));

                ImVec2 txtSz = ImGui::CalcTextSize(buf);
                ImVec2 pos(sp.x - txtSz.x * 0.5f, sp.y - rise - txtSz.y);
                dl->AddText(ImVec2(pos.x + 1, pos.y + 1), shadow, buf);
                dl->AddText(pos, col, buf);
            }
        }
    }
}

} // namespace HitMarkers
