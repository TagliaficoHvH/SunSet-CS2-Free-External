#include "game_globals.h"
#include "offsets/offsets.h"

#include <chrono>
#include <mutex>

namespace GameGlobals {
namespace {

    constexpr int VIEWMATRIX_TTL_MS = 3;
    constexpr int PTR_TTL_MS = 50;

    struct Cache {
        uintptr_t client = 0;
        view_matrix_t vm{};
        uintptr_t localPawn = 0;
        uintptr_t entityList = 0;
        uintptr_t localController = 0;
        uintptr_t globalVars = 0;
        int64_t vmMs = -1;
        int64_t ptrMs = -1;
    };

    std::mutex g_mtx;
    Cache g_cache;

    int64_t NowMs() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    // Reads keep the previous value when RPM fails so a transient read error
    // doesn't blank every feature at once.
    template <typename T>
    bool ReadKeep(Memory& mem, uintptr_t addr, T& out) {
        return mem.ReadRaw(addr, &out, sizeof(T));
    }

    void EnsureFresh(Memory& mem, uintptr_t client) {
        const int64_t now = NowMs();
        std::lock_guard<std::mutex> lk(g_mtx);

        if (g_cache.client != client) {
            g_cache = Cache{};
            g_cache.client = client;
        }
        if (!client) return;

        if (g_cache.vmMs < 0 || (now - g_cache.vmMs) >= VIEWMATRIX_TTL_MS) {
            if (offset::dwViewMatrix)
                ReadKeep(mem, client + offset::dwViewMatrix, g_cache.vm);
            g_cache.vmMs = now;
        }

        if (g_cache.ptrMs < 0 || (now - g_cache.ptrMs) >= PTR_TTL_MS) {
            if (offset::dwLocalPlayerPawn)
                ReadKeep(mem, client + offset::dwLocalPlayerPawn, g_cache.localPawn);
            if (offset::dwEntityList)
                ReadKeep(mem, client + offset::dwEntityList, g_cache.entityList);
            if (offset::dwLocalPlayerController)
                ReadKeep(mem, client + offset::dwLocalPlayerController, g_cache.localController);
            if (offset::dwGlobalVars)
                ReadKeep(mem, client + offset::dwGlobalVars, g_cache.globalVars);
            g_cache.ptrMs = now;
        }
    }
}

view_matrix_t GetViewMatrix(Memory& mem, uintptr_t client) {
    EnsureFresh(mem, client);
    std::lock_guard<std::mutex> lk(g_mtx);
    return g_cache.vm;
}

uintptr_t GetLocalPawn(Memory& mem, uintptr_t client) {
    EnsureFresh(mem, client);
    std::lock_guard<std::mutex> lk(g_mtx);
    return g_cache.localPawn;
}

uintptr_t GetEntityList(Memory& mem, uintptr_t client) {
    EnsureFresh(mem, client);
    std::lock_guard<std::mutex> lk(g_mtx);
    return g_cache.entityList;
}

uintptr_t GetLocalController(Memory& mem, uintptr_t client) {
    EnsureFresh(mem, client);
    std::lock_guard<std::mutex> lk(g_mtx);
    return g_cache.localController;
}

uintptr_t GetGlobalVars(Memory& mem, uintptr_t client) {
    EnsureFresh(mem, client);
    std::lock_guard<std::mutex> lk(g_mtx);
    return g_cache.globalVars;
}

} // namespace GameGlobals
