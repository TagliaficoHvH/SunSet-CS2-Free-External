#include "ViewModel.h"

#include <chrono>
#include <thread>
#include <cstdint>

#include <Windows.h>

#include "../../../cs/offsets/offsets.h"

void HandleViewModel(Memory& mem, std::uintptr_t client) {
    using namespace std::chrono_literals;

    bool wasEnabled = false;
    bool wasScoped = false;
    uint32_t lastActiveWeapon = 0;
    int switchGraceTicks = 0;

    while (true) {
        auto& s = g_Settings.viewModel;

        if (!s.enabled) {
            if (wasEnabled) {
                // Restore defaults when viewmodel/fov feature is toggled off
                if (offset::dwLocalPlayerPawn != 0) {
                    const uintptr_t localPawn = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
                    if (localPawn) {
                        if (offset::m_flViewmodelFOV) {
                            mem.Write<float>(localPawn + offset::m_flViewmodelFOV, 68.0f);
                        }
                        if (offset::m_pCameraServices && offset::m_iFOV) {
                            const uintptr_t cam = mem.Read<uintptr_t>(localPawn + offset::m_pCameraServices);
                            if (cam) {
                                mem.Write<uint32_t>(cam + offset::m_iFOV, 90);
                                if (offset::m_iFOVStart) {
                                    mem.Write<uint32_t>(cam + offset::m_iFOVStart, 90);
                                }
                            }
                        }
                    }
                }
                if (offset::dwLocalPlayerController != 0 && offset::m_iDesiredFOV) {
                    const uintptr_t localController = mem.Read<uintptr_t>(client + offset::dwLocalPlayerController);
                    if (localController) {
                        mem.Write<uint32_t>(localController + offset::m_iDesiredFOV, 90);
                    }
                }
                wasEnabled = false;
                wasScoped = false;
                lastActiveWeapon = 0;
                switchGraceTicks = 0;
            }
            std::this_thread::sleep_for(100ms);
            continue;
        }

        wasEnabled = true;

        if (offset::dwLocalPlayerPawn == 0) {
            std::this_thread::sleep_for(50ms);
            continue;
        }

        const uintptr_t localPawn = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
        if (!localPawn) {
            std::this_thread::sleep_for(5ms);
            continue;
        }

        const int hp = mem.Read<int>(localPawn + offset::m_iHealth);
        if (hp <= 0) {
            std::this_thread::sleep_for(10ms);
            continue;
        }

        bool isScoped = false;
        if (offset::m_bIsScoped) {
            isScoped = mem.Read<bool>(localPawn + offset::m_bIsScoped);
        }

        // Detect weapon switches via m_hActiveWeapon
        if (offset::m_pWeaponServices && offset::m_hActiveWeapon) {
            const uintptr_t weaponServices = mem.Read<uintptr_t>(localPawn + offset::m_pWeaponServices);
            if (weaponServices) {
                const uint32_t currentWeapon = mem.Read<uint32_t>(weaponServices + offset::m_hActiveWeapon);
                if (currentWeapon != 0 && currentWeapon != lastActiveWeapon) {
                    lastActiveWeapon = currentWeapon;
                    switchGraceTicks = 50; // Continuously enforce FOV throughout switch animation
                }
            }
        }

        // Detect unscope transition
        if (wasScoped && !isScoped) {
            switchGraceTicks = 50;
        }
        wasScoped = isScoped;

        float desiredVmFov = static_cast<float>(s.fov);
        if (desiredVmFov < 54.0f)  desiredVmFov = 54.0f;
        if (desiredVmFov > 150.0f) desiredVmFov = 150.0f;

        uint32_t desiredWorldFov = static_cast<uint32_t>(s.fov);
        if (desiredWorldFov < 60)  desiredWorldFov = 60;
        if (desiredWorldFov > 150) desiredWorldFov = 150;

        const bool forceWrite = (switchGraceTicks > 0);
        if (switchGraceTicks > 0) {
            --switchGraceTicks;
        }

        // 1. Viewmodel FOV on local pawn
        if (offset::m_flViewmodelFOV) {
            if (forceWrite) {
                mem.Write<float>(localPawn + offset::m_flViewmodelFOV, desiredVmFov);
            } else {
                float currentVmFov = mem.Read<float>(localPawn + offset::m_flViewmodelFOV);
                if (currentVmFov != desiredVmFov) {
                    mem.Write<float>(localPawn + offset::m_flViewmodelFOV, desiredVmFov);
                }
            }
        }

        // 2. Camera services and Controller FOV (only when not scoped)
        if (!isScoped) {
            // Keep player controller's desired FOV in sync.
            // In CS2, the game engine resets camera FOV to CBasePlayerController::m_iDesiredFOV
            // whenever weapons are switched, deployed, or reloaded. Setting this prevents the engine
            // from ever resetting FOV to the default 90 during weapon switch animations.
            if (offset::dwLocalPlayerController && offset::m_iDesiredFOV) {
                const uintptr_t localController = mem.Read<uintptr_t>(client + offset::dwLocalPlayerController);
                if (localController) {
                    if (forceWrite) {
                        mem.Write<uint32_t>(localController + offset::m_iDesiredFOV, desiredWorldFov);
                    } else {
                        uint32_t currentDesired = mem.Read<uint32_t>(localController + offset::m_iDesiredFOV);
                        if (currentDesired != desiredWorldFov) {
                            mem.Write<uint32_t>(localController + offset::m_iDesiredFOV, desiredWorldFov);
                        }
                    }
                }
            }

            // Camera services current FOV and interpolation start FOV
            if (offset::m_pCameraServices && offset::m_iFOV) {
                const uintptr_t cam = mem.Read<uintptr_t>(localPawn + offset::m_pCameraServices);
                if (cam) {
                    if (forceWrite) {
                        mem.Write<uint32_t>(cam + offset::m_iFOV, desiredWorldFov);
                        if (offset::m_iFOVStart) {
                            mem.Write<uint32_t>(cam + offset::m_iFOVStart, desiredWorldFov);
                        }
                    } else {
                        uint32_t currentFov = mem.Read<uint32_t>(cam + offset::m_iFOV);
                        if (currentFov != desiredWorldFov) {
                            mem.Write<uint32_t>(cam + offset::m_iFOV, desiredWorldFov);
                        }
                        if (offset::m_iFOVStart) {
                            uint32_t currentStart = mem.Read<uint32_t>(cam + offset::m_iFOVStart);
                            if (currentStart != desiredWorldFov) {
                                mem.Write<uint32_t>(cam + offset::m_iFOVStart, desiredWorldFov);
                            }
                        }
                    }
                }
            }
        }

        std::this_thread::sleep_for(1ms);
    }
}