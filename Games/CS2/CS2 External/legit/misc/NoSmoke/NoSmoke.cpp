#include "NoSmoke.h"
#include "../../../cs/entity_list.h"
#include "../../../cs/game_globals.h"
#include "../../../cs/offsets/offsets.h"
#include <string>
#include <unordered_set>
#include <thread>
#include <chrono>


void NoSmokeESP(Memory& mem, std::uintptr_t client) {
    // Entities already forced to "smoke done" — avoids a WriteProcessMemory
    // on every scan iteration for the same projectile. Cleared periodically
    // so a recycled entity address can't suppress a future smoke forever.
    static std::unordered_set<uintptr_t> written;
    static auto lastClear = std::chrono::steady_clock::now();
    while (true) {
        if (!g_Settings.misc.noSmoke) {
            written.clear();
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }
        if (std::chrono::steady_clock::now() - lastClear > std::chrono::seconds(15)) {
            written.clear();
            lastClear = std::chrono::steady_clock::now();
        }
        uintptr_t entity_list = GameGlobals::GetEntityList(mem, client);
        if (!entity_list) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }

        for (int i = 64; i < 1024; i++) {
            uintptr_t itemEntity = EntityList::GetEntity(mem, entity_list, i);
            if (!itemEntity || written.count(itemEntity))
                continue;

            uintptr_t itemInfo = mem.Read<uintptr_t>(itemEntity + 0x10);
            if (!itemInfo)
                continue;

            uintptr_t itemTypePtr = mem.Read<uintptr_t>(itemInfo + 0x20);
            if (!itemTypePtr)
                continue;

            char type[128] = { 0 };
            mem.ReadArray(itemTypePtr, type, sizeof(type));

            std::string className(type);

            // Verificar si es una granada de humo
            if (className == "smokegrenade_projectile") {
                mem.Write<bool>(itemEntity + offset::m_bDidSmokeEffect, true);
                written.insert(itemEntity);
                if (written.size() > 512) written.clear();
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}
