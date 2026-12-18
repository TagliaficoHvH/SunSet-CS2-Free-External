#pragma once
#include <deque>
#include <array>
#include <mutex>
#include <vector>
#include "../../../cs/memory/memory.h"
#include "../../../cs/vectors/vector.h"

constexpr int BT_BONE_HEAD  = 7;
constexpr int BT_BONE_NECK  = 6;
constexpr int BT_BONE_CHEST = 5;
constexpr int BT_BONE_SPINE = 4;
constexpr int BT_BONE_LOWER = 3;
constexpr int BT_BONE_PELVIS = 2;
constexpr int BT_BONE_LSHOULDER = 9;
constexpr int BT_BONE_LARM  = 10;
constexpr int BT_BONE_LHAND = 11;
constexpr int BT_BONE_RSHOULDER = 13;
constexpr int BT_BONE_RARM  = 14;
constexpr int BT_BONE_RHAND = 15;
constexpr int BT_BONE_RHIP  = 17;
constexpr int BT_BONE_RKNEE = 18;
constexpr int BT_BONE_RFOOT = 19;
constexpr int BT_BONE_LHIP  = 20;
constexpr int BT_BONE_LKNEE = 21;
constexpr int BT_BONE_LFOOT = 22;

constexpr int BT_BONE_COUNT = 18;
constexpr int BT_BONE_INDICES[BT_BONE_COUNT] = {
    BT_BONE_HEAD, BT_BONE_NECK, BT_BONE_CHEST, BT_BONE_SPINE,
    BT_BONE_LOWER, BT_BONE_PELVIS,
    BT_BONE_LSHOULDER, BT_BONE_LARM, BT_BONE_LHAND,
    BT_BONE_RSHOULDER, BT_BONE_RARM, BT_BONE_RHAND,
    BT_BONE_RHIP, BT_BONE_RKNEE, BT_BONE_RFOOT,
    BT_BONE_LHIP, BT_BONE_LKNEE, BT_BONE_LFOOT
};

struct BacktrackBoneConnection {
    int boneIdx1, boneIdx2;
};

constexpr BacktrackBoneConnection BT_CONNECTIONS[] = {
    {6, 5}, {5, 4}, {4, 3}, {3, 2},
    {2, 11}, {2, 14},
    {5, 7}, {7, 8}, {8, 9},
    {5, 10}, {10, 11}, {11, 12},
    {14, 15}, {15, 16},
    {17, 18}, {18, 19}
};
constexpr int BT_CONN_COUNT = 16;

struct BacktrackRecord {
    float simTime = 0.f;
    Vector3 origin{};
    Vector3 bones[BT_BONE_COUNT]{};
};

struct BacktrackPlayer {
    uintptr_t pawnAddr = 0;
    std::deque<BacktrackRecord> records;
};

struct BacktrackData {
    BacktrackPlayer players[65];
    std::mutex mtx;
    bool inGame = false;
};

extern BacktrackData g_backtrack;

void HandleBacktrack(Memory& mem, std::uintptr_t client);
void RenderBacktrack(Memory& mem, std::uintptr_t client);
