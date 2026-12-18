#include "FakeAngles.h"
#include "../../../cs/vectors/vector.h"
#include "../../../cs/offsets/offsets.h"
#include <thread>


void HandleFakeAngles(Memory& mem, std::uintptr_t client) {
    while (true) {
        if (g_Settings.misc.fakeAngles) {
            uintptr_t localPlayer = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
            Vector3 viewAngles = mem.Read<Vector3>(localPlayer + offset::dwViewAngles);

            Vector3 newAngles = {
                viewAngles.x,
                viewAngles.y - 90.0f,
                viewAngles.z
            };

            mem.Write(localPlayer + offset::v_angle, newAngles);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}