#include "NoSmoke.h"
#include "../../../cs/offsets/offsets.h"
#include <string>


void NoSmokeESP(Memory& mem, std::uintptr_t client) {
    while (true) {
        if (g_Settings.misc.noSmoke) {
            uintptr_t entity_list = mem.Read<uintptr_t>(client + offset::dwEntityList);

            for (int i = 64; i < 1024; i++) {
                uintptr_t itemEntityListEntry = mem.Read<uintptr_t>(entity_list + 8LL * ((i & 0x7FFF) >> 9) + 16);
                if (!itemEntityListEntry)
                    continue;

                uintptr_t itemEntity = mem.Read<uintptr_t>(itemEntityListEntry + 0x70 * (i & 0x1FF));
                if (!itemEntity)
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
                }
            }
        }
    }
}