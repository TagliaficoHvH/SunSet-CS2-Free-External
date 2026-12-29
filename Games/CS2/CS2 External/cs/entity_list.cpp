#include "entity_list.h"

#include <array>
#include <chrono>
#include <cstring>
#include <mutex>
#include <shared_mutex>
#include <unordered_map>
#include <vector>

namespace EntityList {
namespace {

    // The entity list is two levels deep:
    //   entityList + 0x10 + 8*page        -> page pointer (64 pages cover idx & 0x7FFF)
    //   page + 0x70*slot                  -> entity pointer (512 slots per page)
    // Instead of 2 RPM calls per lookup we cache the page table (one 512B read)
    // and bulk-read each page (57KB) lazily, refreshed every ~12ms. Hot pages
    // (players/items) refresh constantly; cold pages only when touched.
    constexpr int MAX_PAGES = 64;
    constexpr int SLOTS_PER_PAGE = 512;
    constexpr size_t SLOT_STRIDE = 0x70;
    constexpr size_t PAGE_BYTES = SLOTS_PER_PAGE * SLOT_STRIDE; // 57344
    constexpr int TABLE_TTL_MS = 12;
    constexpr int PAGE_TTL_MS = 12;

    struct PageCache {
        uintptr_t pageAddr = 0;
        int64_t refreshMs = -1; // -1 = needs refresh
        std::array<uintptr_t, SLOTS_PER_PAGE> ents{};
    };

    std::shared_mutex g_mtx;
    uintptr_t g_entityList = 0;
    int64_t g_tableRefreshMs = -1;
    std::array<uintptr_t, MAX_PAGES> g_pageTable{};
    std::array<PageCache, MAX_PAGES> g_pages{};
    std::vector<uint8_t> g_pageBuf;

    int64_t NowMs() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    void ResetPages() {
        for (auto& p : g_pages) {
            p.pageAddr = 0;
            p.refreshMs = -1;
        }
    }

    // Caller must hold g_mtx exclusively.
    bool RefreshTable(Memory& mem, uintptr_t entityList) {
        if (g_entityList != entityList) {
            g_entityList = entityList;
            g_tableRefreshMs = -1;
            ResetPages();
        }
        if (!mem.ReadRaw(entityList + 0x10, g_pageTable.data(), MAX_PAGES * sizeof(uintptr_t))) {
            return false;
        }
        // Pages whose address changed must be re-read.
        for (int p = 0; p < MAX_PAGES; ++p) {
            if (g_pages[p].pageAddr != g_pageTable[p]) {
                g_pages[p].pageAddr = g_pageTable[p];
                g_pages[p].refreshMs = -1;
            }
        }
        g_tableRefreshMs = NowMs();
        return true;
    }

    // Caller must hold g_mtx exclusively.
    void RefreshPage(Memory& mem, int page) {
        PageCache& pc = g_pages[page];
        pc.pageAddr = g_pageTable[page];
        pc.refreshMs = NowMs(); // mark attempted even on failure to avoid RPM spam
        if (!pc.pageAddr) {
            pc.ents.fill(0);
            return;
        }
        if (g_pageBuf.size() < PAGE_BYTES) g_pageBuf.resize(PAGE_BYTES);
        // Zero-fill first: ReadProcessMemory may return short reads and we
        // must not leak stale pointers from a previous page into the tail.
        std::memset(g_pageBuf.data(), 0, PAGE_BYTES);
        if (!mem.ReadRaw(pc.pageAddr, g_pageBuf.data(), PAGE_BYTES)) {
            pc.ents.fill(0);
            return;
        }
        for (int i = 0; i < SLOTS_PER_PAGE; ++i) {
            pc.ents[i] = *reinterpret_cast<const uintptr_t*>(g_pageBuf.data() + i * SLOT_STRIDE);
        }
    }

    // Small per-entity value caches (pawn handle, vitals, bone array, local
    // controller slot). One mutex is enough: every critical section is a
    // hashmap probe, and the RPM work happens outside lookups.
    std::mutex g_auxMtx;

    struct TimedU32 { uint32_t value = 0; int64_t ms = -1; };
    struct TimedI64 { int64_t value = 0; int64_t ms = -1; };

    constexpr int PAWN_HANDLE_TTL_MS = 200;
    constexpr int LOCAL_CTRL_TTL_MS = 500;
    constexpr int VITALS_TTL_MS = 100;
    constexpr int BONE_ARRAY_TTL_MS = 100;
    constexpr size_t AUX_CACHE_CAP = 512;

    std::unordered_map<uintptr_t, TimedU32> g_pawnHandles;   // controller -> m_hPlayerPawn
    std::unordered_map<uintptr_t, TimedI64> g_teams;        // entity -> m_iTeamNum
    std::unordered_map<uintptr_t, TimedI64> g_health;       // pawn -> m_iHealth
    std::unordered_map<uintptr_t, TimedI64> g_boneArrays;   // pawn -> bone array ptr

    struct LocalCtrlCache {
        uintptr_t entityList = 0;
        uintptr_t localController = 0;
        LocalControllerInfo info;
        int64_t ms = -1;
    } g_localCtrl;

    template <typename Map>
    void AuxClearIfFull(Map& m) {
        if (m.size() > AUX_CACHE_CAP) m.clear();
    }

} // namespace

uintptr_t GetEntity(Memory& mem, uintptr_t entityList, int index) {
    if (!entityList || index < 0) return 0;

    const int idx = index & 0x7FFF;
    const int page = idx >> 9;
    const int slot = idx & 0x1FF;
    if (page >= MAX_PAGES) return 0;

    const int64_t now = NowMs();

    // Fast path: everything fresh -> shared read, zero RPM.
    {
        std::shared_lock<std::shared_mutex> lk(g_mtx);
        if (g_entityList == entityList && g_tableRefreshMs >= 0 &&
            (now - g_tableRefreshMs) < TABLE_TTL_MS) {
            const PageCache& pc = g_pages[page];
            if (pc.pageAddr == g_pageTable[page] &&
                pc.refreshMs >= 0 && (now - pc.refreshMs) < PAGE_TTL_MS) {
                return pc.ents[slot];
            }
        }
    }

    // Slow path: refresh table and/or the requested page.
    std::unique_lock<std::shared_mutex> lk(g_mtx);
    if (g_entityList != entityList || g_tableRefreshMs < 0 ||
        (NowMs() - g_tableRefreshMs) >= TABLE_TTL_MS) {
        if (!RefreshTable(mem, entityList)) return 0;
    }

    PageCache& pc = g_pages[page];
    if (pc.pageAddr != g_pageTable[page] ||
        pc.refreshMs < 0 || (NowMs() - pc.refreshMs) >= PAGE_TTL_MS) {
        RefreshPage(mem, page);
    }
    return pc.ents[slot];
}

uintptr_t GetPawnFromController(Memory& mem, uintptr_t entityList, uintptr_t controller) {
    if (!controller) return 0;

    const int64_t now = NowMs();
    uint32_t pawnHandle = 0;
    bool haveHandle = false;

    {
        std::lock_guard<std::mutex> lk(g_auxMtx);
        auto it = g_pawnHandles.find(controller);
        if (it != g_pawnHandles.end() && (now - it->second.ms) < PAWN_HANDLE_TTL_MS) {
            pawnHandle = it->second.value;
            haveHandle = true;
        }
    }

    if (!haveHandle) {
        pawnHandle = mem.Read<uint32_t>(controller + offset::m_hPlayerPawn);
        std::lock_guard<std::mutex> lk(g_auxMtx);
        AuxClearIfFull(g_pawnHandles);
        g_pawnHandles[controller] = TimedU32{ pawnHandle, now };
    }

    return GetEntityFromHandle(mem, entityList, pawnHandle);
}

LocalControllerInfo FindLocalController(Memory& mem, uintptr_t entityList, uintptr_t localController) {
    if (!entityList) return {};

    const int64_t now = NowMs();
    {
        std::lock_guard<std::mutex> lk(g_auxMtx);
        if (g_localCtrl.entityList == entityList &&
            g_localCtrl.localController == localController &&
            g_localCtrl.ms >= 0 && (now - g_localCtrl.ms) < LOCAL_CTRL_TTL_MS) {
            return g_localCtrl.info;
        }
    }

    LocalControllerInfo info;
    for (int i = 0; i < 64; i++) {
        uintptr_t ctrl = GetEntity(mem, entityList, i);
        if (!ctrl) continue;
        if (ctrl == localController ||
            (offset::m_bIsLocalPlayerController && mem.Read<bool>(ctrl + offset::m_bIsLocalPlayerController))) {
            info.index = i;
            info.pawnIndex = mem.Read<uint32_t>(ctrl + offset::m_hPlayerPawn) & 0x7FFF;
            break;
        }
    }

    std::lock_guard<std::mutex> lk(g_auxMtx);
    g_localCtrl.entityList = entityList;
    g_localCtrl.localController = localController;
    g_localCtrl.info = info;
    g_localCtrl.ms = now;
    return info;
}

int ReadTeamNum(Memory& mem, uintptr_t entity) {
    if (!entity || !offset::m_iTeamNum) return 0;

    const int64_t now = NowMs();
    {
        std::lock_guard<std::mutex> lk(g_auxMtx);
        auto it = g_teams.find(entity);
        if (it != g_teams.end() && (now - it->second.ms) < VITALS_TTL_MS)
            return static_cast<int>(it->second.value);
    }

    const int v = mem.Read<int>(entity + offset::m_iTeamNum);
    std::lock_guard<std::mutex> lk(g_auxMtx);
    AuxClearIfFull(g_teams);
    g_teams[entity] = TimedI64{ v, now };
    return v;
}

int ReadHealth(Memory& mem, uintptr_t pawn) {
    if (!pawn || !offset::m_iHealth) return 0;

    const int64_t now = NowMs();
    {
        std::lock_guard<std::mutex> lk(g_auxMtx);
        auto it = g_health.find(pawn);
        if (it != g_health.end() && (now - it->second.ms) < VITALS_TTL_MS)
            return static_cast<int>(it->second.value);
    }

    const int v = mem.Read<int>(pawn + offset::m_iHealth);
    std::lock_guard<std::mutex> lk(g_auxMtx);
    AuxClearIfFull(g_health);
    g_health[pawn] = TimedI64{ v, now };
    return v;
}

uintptr_t GetBoneArray(Memory& mem, uintptr_t pawn) {
    if (!pawn || !offset::m_pGameSceneNode || !offset::m_modelState) return 0;

    const int64_t now = NowMs();
    {
        std::lock_guard<std::mutex> lk(g_auxMtx);
        auto it = g_boneArrays.find(pawn);
        if (it != g_boneArrays.end() && (now - it->second.ms) < BONE_ARRAY_TTL_MS)
            return static_cast<uintptr_t>(it->second.value);
    }

    uintptr_t gs = mem.Read<uintptr_t>(pawn + offset::m_pGameSceneNode);
    uintptr_t ba = gs ? mem.Read<uintptr_t>(gs + offset::m_modelState + 0x80) : 0;

    std::lock_guard<std::mutex> lk(g_auxMtx);
    AuxClearIfFull(g_boneArrays);
    g_boneArrays[pawn] = TimedI64{ static_cast<int64_t>(ba), now };
    return ba;
}

bool ReadBonePositions(Memory& mem, uintptr_t boneArray, int boneCount, Vector3* outPositions) {
    if (!boneArray || !outPositions || boneCount <= 0 || boneCount > 128) return false;

    // Bone slots are 32 bytes; the position Vector3 sits at offset 0.
    constexpr size_t BONE_STRIDE = 32;
    uint8_t buf[128 * BONE_STRIDE];
    const size_t bytes = static_cast<size_t>(boneCount) * BONE_STRIDE;
    if (!mem.ReadRaw(boneArray, buf, bytes)) return false;

    for (int i = 0; i < boneCount; ++i) {
        std::memcpy(&outPositions[i], buf + i * BONE_STRIDE, sizeof(Vector3));
    }
    return true;
}

} // namespace EntityList
