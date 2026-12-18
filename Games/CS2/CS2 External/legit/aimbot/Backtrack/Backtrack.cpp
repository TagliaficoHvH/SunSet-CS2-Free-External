#include "Backtrack.h"

#include <thread>
#include <chrono>
#include <algorithm>
#include <Windows.h>

#include "../../../cs/offsets/offsets.h"
#include "../../../cs/settings/Settings.h"
#include "../../../cs/vectors/view_matrix.hpp"
#include "../../../cs/memory/memory.h"
#include "../../../legit/esp/esp.h"
#include "../../../ImGui/imgui.h"

BacktrackData g_backtrack;

static bool IsInGame(Memory& mem, uintptr_t client)
{
    uintptr_t local = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
    if (!local) return false;
    int hp = mem.Read<int>(local + offset::m_iHealth);
    return hp > 0;
}

static float GetSimulationTime(Memory& mem, uintptr_t pawn)
{
    return mem.Read<float>(pawn + offset::m_flSimulationTime);
}

void HandleBacktrack(Memory& mem, uintptr_t client)
{
    using namespace std::chrono_literals;

    while (true) {
        auto& s = g_Settings.backtrack;

        if (!s.drawSkeleton) {
            g_backtrack.inGame = false;
            std::this_thread::sleep_for(100ms);
            continue;
        }

        if (!IsInGame(mem, client)) {
            g_backtrack.inGame = false;
            std::this_thread::sleep_for(200ms);
            continue;
        }

        g_backtrack.inGame = true;

        uintptr_t localPawn = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
        if (!localPawn) {
            std::this_thread::sleep_for(50ms);
            continue;
        }

        int localTeam = mem.Read<int>(localPawn + offset::m_iTeamNum);
        uintptr_t entityList = mem.Read<uintptr_t>(client + offset::dwEntityList);
        if (!entityList) {
            std::this_thread::sleep_for(50ms);
            continue;
        }

        {
            std::lock_guard<std::mutex> lock(g_backtrack.mtx);

            for (int idx = 1; idx < 65; idx++) {
                uintptr_t listEntry = mem.Read<uintptr_t>(
                    entityList + (8 * (idx & 0x7FFF) >> 9) + 16);
                if (!listEntry) {
                    g_backtrack.players[idx].records.clear();
                    g_backtrack.players[idx].pawnAddr = 0;
                    continue;
                }

                uintptr_t controller = mem.Read<uintptr_t>(
                    listEntry + 0x70 * (idx & 0x1FF));
                if (!controller) {
                    g_backtrack.players[idx].records.clear();
                    g_backtrack.players[idx].pawnAddr = 0;
                    continue;
                }

                uint32_t pawnHandle = mem.Read<uint32_t>(
                    controller + offset::m_hPlayerPawn);
                if (!pawnHandle || pawnHandle == 0xFFFFFFFF) {
                    g_backtrack.players[idx].records.clear();
                    g_backtrack.players[idx].pawnAddr = 0;
                    continue;
                }

                uintptr_t pawnListEntry = mem.Read<uintptr_t>(
                    entityList + 0x8 * ((pawnHandle & 0x7FF) >> 9) + 16);
                if (!pawnListEntry) {
                    g_backtrack.players[idx].records.clear();
                    g_backtrack.players[idx].pawnAddr = 0;
                    continue;
                }

                uintptr_t pawn = mem.Read<uintptr_t>(
                    pawnListEntry + 0x70 * (pawnHandle & 0x1FF));
                if (!pawn || pawn == localPawn) {
                    g_backtrack.players[idx].records.clear();
                    g_backtrack.players[idx].pawnAddr = 0;
                    continue;
                }

                int team = mem.Read<int>(controller + offset::m_iTeamNum);
                if (team == localTeam) {
                    g_backtrack.players[idx].records.clear();
                    g_backtrack.players[idx].pawnAddr = 0;
                    continue;
                }

                int hp = mem.Read<int>(pawn + offset::m_iHealth);
                if (hp <= 0 || hp > 100) {
                    g_backtrack.players[idx].records.clear();
                    g_backtrack.players[idx].pawnAddr = 0;
                    continue;
                }

                auto& player = g_backtrack.players[idx];
                bool isNew = (player.pawnAddr != pawn);
                player.pawnAddr = pawn;

                float simTime = GetSimulationTime(mem, pawn);

                if (!isNew && !player.records.empty()) {
                    float lastSim = player.records.back().simTime;
                    if (simTime <= lastSim) {
                        std::this_thread::sleep_for(std::chrono::microseconds(500));
                        continue;
                    }
                }

                uint64_t gameScene = mem.Read<uint64_t>(
                    pawn + offset::m_pGameSceneNode);
                if (!gameScene) continue;

                uint64_t boneArray = mem.Read<uint64_t>(
                    gameScene + offset::m_modelState + 0x80);
                if (!boneArray) continue;

                BacktrackRecord rec;
                rec.simTime = simTime;
                rec.origin = mem.Read<Vector3>(pawn + offset::m_vOldOrigin);

                for (int b = 0; b < BT_BONE_COUNT; b++) {
                    rec.bones[b] = mem.Read<Vector3>(
                        boneArray + BT_BONE_INDICES[b] * 32);
                }

                player.records.push_back(rec);
                while (player.records.size() > 32) {
                    player.records.pop_front();
                }
            }
        }

        std::this_thread::sleep_for(10ms);
    }
}

static int BoneIdxToArrayPos(int boneIdx)
{
    for (int i = 0; i < BT_BONE_COUNT; i++) {
        if (BT_BONE_INDICES[i] == boneIdx) return i;
    }
    return -1;
}

static constexpr int BT_SKEL_CONNECTIONS[][2] = {
    {7, 6}, {6, 5}, {5, 4}, {4, 3}, {3, 2},
    {2, 20}, {2, 17},
    {5, 9}, {9, 10}, {10, 11},
    {5, 13}, {13, 14}, {14, 15},
    {17, 18}, {18, 19},
    {20, 21}, {21, 22}
};
static constexpr int BT_SKEL_CONN_COUNT = 17;

void RenderBacktrack(Memory& mem, uintptr_t client)
{
    auto& s = g_Settings.backtrack;
    if (!s.drawSkeleton || !g_backtrack.inGame) return;

    view_matrix_t viewMatrix = mem.Read<view_matrix_t>(
        client + offset::dwViewMatrix);

    std::lock_guard<std::mutex> lock(g_backtrack.mtx);

    auto draw = ImGui::GetBackgroundDrawList();

    RGBs activeColor = GetColorForMode(s.colorMode, s.colorSpeed, s.skeletonColor);
    ImU32 baseColor = IM_COL32(
        static_cast<int>(activeColor.r * 255.0f),
        static_cast<int>(activeColor.g * 255.0f),
        static_cast<int>(activeColor.b * 255.0f),
        255
    );

    for (int p = 1; p < 65; p++) {
        auto& player = g_backtrack.players[p];
        if (!player.pawnAddr || player.records.empty()) continue;

        size_t totalRecs = player.records.size();
        if (totalRecs < 1) continue;

        for (size_t r = 0; r < totalRecs; r++) {
            auto& rec = player.records[r];

            float ageRatio = static_cast<float>(r + 1) / static_cast<float>(totalRecs + 1);
            int alpha = static_cast<int>(ageRatio * 180.0f);
            if (alpha < 5) continue;
            float thickness = ageRatio * s.skeletonThickness;
            if (thickness < 0.5f) thickness = 0.5f;

            ImU32 col = (baseColor & 0x00FFFFFF) | (alpha << 24);

            for (int c = 0; c < BT_SKEL_CONN_COUNT; c++) {
                int aidx1 = BoneIdxToArrayPos(BT_SKEL_CONNECTIONS[c][0]);
                int aidx2 = BoneIdxToArrayPos(BT_SKEL_CONNECTIONS[c][1]);
                if (aidx1 < 0 || aidx2 < 0) continue;

                Vector3 wts1 = rec.bones[aidx1].WTS(viewMatrix);
                Vector3 wts2 = rec.bones[aidx2].WTS(viewMatrix);

                if (wts1.z < 0.01f || wts2.z < 0.01f) continue;
                if (!wts1.IsValid() || !wts2.IsValid()) continue;

                draw->AddLine(
                    ImVec2(wts1.x, wts1.y),
                    ImVec2(wts2.x, wts2.y),
                    col, thickness
                );
            }
        }
    }
}
