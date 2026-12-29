#include "chams.h"
#include "chams_meshes.h"
#include "chams_gpu.h"
#include "../vischeck/vischeck_manager.h"
#include "../aimbot/aimbot.h"
#include "../../gui_v2/app_context.h"
#include "../../cs/settings/Settings.h"
#include "../../cs/memory/memory.h"
#include "../../cs/entity_list.h"
#include "../../cs/game_globals.h"
#include "../../cs/offsets/offsets.h"
#include "../esp/esp.h"

#include <cstring>
#include <algorithm>
#include <unordered_map>
#include <chrono>

struct PlayerVisTransition {
    float factor = 0.0f;
    std::chrono::steady_clock::time_point lastTime = std::chrono::steady_clock::now();
};
static std::unordered_map<uintptr_t, PlayerVisTransition> s_visTransitions;

void Chams_Initialize()
{
    if (g_device && g_device_context)
    {
        chams::g_chams_meshes.initialize(g_device, g_device_context);
    }
}

void Chams_Shutdown()
{
    chams::g_chams_meshes.shutdown();
    s_visTransitions.clear();
}

void Chams_RenderFrame(Memory& mem, uintptr_t client)
{
    VisCheck_Update(mem, client);

    if (!g_Settings.chams.enabled)
        return;

    if (!chams::g_chams_meshes.ready() || !chams::g_chams_gpu.ready())
        return;

    if (!g_device_context)
        return;

    uintptr_t localPlayer = GameGlobals::GetLocalPawn(mem, client);
    if (!localPlayer)
        return;

    int localTeam = EntityList::ReadTeamNum(mem, localPlayer);
    if (localTeam != 2 && localTeam != 3)
        return;

    uintptr_t entity_list = GameGlobals::GetEntityList(mem, client);
    if (!entity_list)
        return;

    // Set viewport
    D3D11_VIEWPORT vp{};
    vp.Width = (g_Settings.screen.width > 0) ? static_cast<float>(g_Settings.screen.width) : 1920.0f;
    vp.Height = (g_Settings.screen.height > 0) ? static_cast<float>(g_Settings.screen.height) : 1080.0f;
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    vp.TopLeftX = 0;
    vp.TopLeftY = 0;
    g_device_context->RSSetViewports(1, &vp);

    // Read view-projection matrix from game memory
    chams::Matrix4x4 view_proj{};
    view_matrix_t vm = GameGlobals::GetViewMatrix(mem, client);
    std::memcpy(view_proj.mat, vm.matrix, sizeof(view_proj.mat));

    // Resolve local controller index for spotted check (cached ~500ms)
    int localControllerIndex = -1;
    uint32_t localPawnIndex = 0;
    uintptr_t localController = GameGlobals::GetLocalController(mem, client);
    {
        EntityList::LocalControllerInfo lci =
            EntityList::FindLocalController(mem, entity_list, localController);
        localControllerIndex = lci.index;
        localPawnIndex = lci.pawnIndex;
    }

    // Local eye position is identical for every enemy — compute once.
    Vector3 localOrigin = mem.Read<Vector3>(localPlayer + offset::m_vOldOrigin);
    Vector3 localViewOffset = (offset::m_vecViewOffset)
        ? mem.Read<Vector3>(localPlayer + offset::m_vecViewOffset)
        : Vector3(0.0f, 0.0f, 64.0f);
    float eyeZ = 64.0f;
    if (localViewOffset.z >= 35.0f && localViewOffset.z <= 75.0f) {
        eyeZ = localViewOffset.z;
    } else if (offset::m_fFlags) {
        uint32_t flags = mem.Read<uint32_t>(localPlayer + offset::m_fFlags);
        eyeZ = (flags & (1 << 1)) ? 46.0f : 64.0f;
    }
    const Vector3 localEye = localOrigin + Vector3(0.0f, 0.0f, eyeZ);

    // Current weapon for the wallbang damage gate (cached ~250ms, only when needed)
    static uint16_t s_weaponId = 0;
    static auto s_weaponTime = std::chrono::steady_clock::time_point{};
    if (g_Settings.chams.wallbangChams && VisCheck_HasMap()) {
        auto now = std::chrono::steady_clock::now();
        if (now - s_weaponTime > std::chrono::milliseconds(250)) {
            s_weaponTime = now;
            s_weaponId = GetCurrentWeaponIndex(mem, client, localPlayer);
        }
    }

    // Resolve colors
    RGBs visRgb = GetColorForMode(g_Settings.chams.colorModeVisible, g_Settings.chams.speedVisible, g_Settings.chams.visibleColor);
    RGBs occRgb = GetColorForMode(g_Settings.chams.colorModeOccluded, g_Settings.chams.speedOccluded, g_Settings.chams.occludedColor);

    chams::ChamsColor vis_color{
        static_cast<uint8_t>(std::clamp(visRgb.r * 255.0f, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(visRgb.g * 255.0f, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(visRgb.b * 255.0f, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(g_Settings.chams.visibleAlpha * 255.0f, 0.0f, 255.0f))
    };

    chams::ChamsColor occ_color{
        static_cast<uint8_t>(std::clamp(occRgb.r * 255.0f, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(occRgb.g * 255.0f, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(occRgb.b * 255.0f, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(g_Settings.chams.occludedAlpha * 255.0f, 0.0f, 255.0f))
    };

    // Wallbangable (occluded but penetrable) — rendered through the occluded
    // color slot so the shader transition logic stays untouched.
    chams::ChamsColor pen_color{
        static_cast<uint8_t>(std::clamp(g_Settings.chams.wallbangColor.r * 255.0f, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(g_Settings.chams.wallbangColor.g * 255.0f, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(g_Settings.chams.wallbangColor.b * 255.0f, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(g_Settings.chams.wallbangAlpha * 255.0f, 0.0f, 255.0f))
    };

    // Clean up stale transition states periodically
    if (s_visTransitions.size() > 96) {
        s_visTransitions.clear();
    }

    // Begin D3D chams pass (saves state)
    chams::g_chams_gpu.begin_pass();

    // Draw all enemy pawns
    for (int i = 0; i < 64; ++i) {
        uintptr_t playerController = EntityList::GetEntity(mem, entity_list, i);
        if (!playerController) continue;

        uintptr_t pCSPlayerPawn = EntityList::GetPawnFromController(mem, entity_list, playerController);
        if (!pCSPlayerPawn || pCSPlayerPawn == localPlayer) continue;

        int health = EntityList::ReadHealth(mem, pCSPlayerPawn);
        if (health <= 0 || health > 100) continue;

        int playerTeam = EntityList::ReadTeamNum(mem, pCSPlayerPawn);
        if (playerTeam == localTeam) continue;

        bool isVisible = false;
        bool isPenetrable = false;
        if (VisCheck_HasMap()) {
            uintptr_t bonearray = EntityList::GetBoneArray(mem, pCSPlayerPawn);
            Vector3 targetOrigin = mem.Read<Vector3>(pCSPlayerPawn + offset::m_vOldOrigin);

            if (bonearray) {
                // Multi-point bone check: head(6), chest(4), pelvis(0), left shoulder(8), right shoulder(12), left knee(18), right knee(21)
                // One bulk RPM for bones 0-21 instead of one RPM per bone.
                static constexpr int kBoneCount = 22;
                Vector3 boneBuf[kBoneCount];
                static constexpr int checkBones[] = { 6, 4, 0, 8, 12, 18, 21 };
                if (EntityList::ReadBonePositions(mem, bonearray, kBoneCount, boneBuf)) {
                    for (int b : checkBones) {
                        const Vector3& bonePos = boneBuf[b];
                        if (bonePos.IsValid() && bonePos.DistTo(targetOrigin) < 150.0f) {
                            if (VisCheck_IsVisibleCached(localEye, bonePos)) {
                                isVisible = true;
                                break;
                            }
                        }
                    }
                }
            }
            if (!isVisible) {
                if (VisCheck_IsVisibleCached(localEye, targetOrigin + Vector3(0.0f, 0.0f, 64.0f)) ||
                    VisCheck_IsVisibleCached(localEye, targetOrigin + Vector3(0.0f, 0.0f, 40.0f))) {
                    isVisible = true;
                }
            }
            // Occluded but wallbangable with positive estimated damage
            if (!isVisible && g_Settings.chams.wallbangChams) {
                isPenetrable = VisCheck_EstimateHitDamage(s_weaponId, localEye,
                    targetOrigin + Vector3(0.0f, 0.0f, 64.0f), nullptr) > 0.0f;
            }
        } else {
            const uintptr_t spottedBase = pCSPlayerPawn + (offset::m_entitySpottedState ? offset::m_entitySpottedState : 0x1E88);
            const uint64_t bSpottedByMask = mem.Read<uint64_t>(spottedBase + 0xC);
            const bool bSpotted = mem.Read<bool>(spottedBase + (offset::m_bSpotted ? offset::m_bSpotted : 0x8));

            if (localControllerIndex >= 0) {
                if (localControllerIndex > 0 && (bSpottedByMask & (1ULL << (localControllerIndex - 1))) != 0) {
                    isVisible = true;
                } else if (localControllerIndex < 64 && (bSpottedByMask & (1ULL << localControllerIndex)) != 0) {
                    isVisible = true;
                }
            }
            if (!isVisible && localPawnIndex > 0 && localPawnIndex < 64) {
                if ((bSpottedByMask & (1ULL << (localPawnIndex - 1))) != 0 || (bSpottedByMask & (1ULL << localPawnIndex)) != 0) {
                    isVisible = true;
                }
            }
            if (!isVisible && localControllerIndex < 0 && bSpotted) {
                isVisible = true;
            }
        }

        // Compute smooth transition factor (0.0f = full occluded, 1.0f = full visible)
        float visFactor = isVisible ? 1.0f : 0.0f;
        if (g_Settings.chams.smoothTransition) {
            auto now = std::chrono::steady_clock::now();
            auto it = s_visTransitions.find(pCSPlayerPawn);
            if (it == s_visTransitions.end()) {
                s_visTransitions[pCSPlayerPawn] = { isVisible ? 1.0f : 0.0f, now };
                visFactor = isVisible ? 1.0f : 0.0f;
            } else {
                float dt = std::chrono::duration<float>(now - it->second.lastTime).count();
                it->second.lastTime = now;
                if (dt > 0.1f) dt = 0.1f;
                if (dt < 0.001f) dt = 0.001f;

                float target = isVisible ? 1.0f : 0.0f;
                float speed = (std::max)(1.0f, g_Settings.chams.transitionSpeed);
                // Responsive fade in when peeking into view (speed * 1.5), smooth fade out when retreating
                float effectiveSpeed = isVisible ? (speed * 1.5f) : speed;

                if (it->second.factor < target) {
                    it->second.factor = std::min(it->second.factor + effectiveSpeed * dt, target);
                } else if (it->second.factor > target) {
                    it->second.factor = std::max(it->second.factor - effectiveSpeed * dt, target);
                }
                visFactor = it->second.factor;
            }
        }

        chams::g_chams_meshes.draw_player(
            pCSPlayerPawn,
            playerTeam,
            visFactor,
            view_proj,
            vis_color,
            isPenetrable ? pen_color : occ_color,
            g_Settings.chams.wireframe,
            g_Settings.chams.wireframeAlpha
        );
    }

    // End D3D chams pass (restores state for ImGui)
    chams::g_chams_gpu.end_pass();
}
