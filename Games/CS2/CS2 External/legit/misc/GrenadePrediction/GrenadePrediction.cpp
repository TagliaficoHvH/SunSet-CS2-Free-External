#include "GrenadePrediction.h"

#include <thread>
#include <chrono>
#include <cmath>
#include <mutex>

#include <Windows.h>

#include "../../../cs/offsets/offsets.h"
#include "../../../cs/weapon_index.h"
#include "../../../cs/vectors/vector.h"

static constexpr float CS_GRAVITY = 800.0f;
static constexpr float CS_TICK_INTERVAL = 1.0f / 64.0f;

struct GrenadePhysics {
    float speed;
    float gravity;
    float bounce;
    float friction;
};

static GrenadePhysics GetGrenadePhysics(GrenadeType type)
{
    switch (type) {
    case GRENADE_HE:      return { 1760.0f, 800.0f, 0.45f, 0.4f };
    case GRENADE_FLASH:   return { 1760.0f, 800.0f, 0.45f, 0.4f };
    case GRENADE_SMOKE:   return { 1500.0f, 800.0f, 0.45f, 0.4f };
    case GRENADE_MOLOTOV: return { 1300.0f, 800.0f, 0.45f, 0.4f };
    case GRENADE_DECOY:   return { 1760.0f, 800.0f, 0.45f, 0.4f };
    case GRENADE_INC:     return { 1300.0f, 800.0f, 0.45f, 0.4f };
    default:              return { 1500.0f, 800.0f, 0.45f, 0.4f };
    }
}

static GrenadeInfo g_prediction{};

static uint16_t GetGrenadeTypeFromWeapon(uint16_t weaponId)
{
    switch (weaponId) {
    case 43: return GRENADE_FLASH;
    case 44: return GRENADE_HE;
    case 45: return GRENADE_SMOKE;
    case 46: return GRENADE_MOLOTOV;
    case 47: return GRENADE_DECOY;
    case 48: return GRENADE_INC;
    default: return GRENADE_NONE;
    }
}

static Vector3 AngleToDirection(const Vector3& angles)
{
    float pitch = angles.x * (3.14159265f / 180.0f);
    float yaw = angles.y * (3.14159265f / 180.0f);

    float cosPitch = std::cos(pitch);
    return Vector3(
        std::cos(yaw) * cosPitch,
        std::sin(yaw) * cosPitch,
        -std::sin(pitch)
    );
}

static Vector3 CalculateThrowVelocity(const Vector3& viewAngles, float throwStrength, const Vector3& playerVelocity)
{
    Vector3 adj = viewAngles;

    if (adj.x < -89.0f)
        adj.x += 360.0f;
    else if (adj.x > 89.0f)
        adj.x -= 360.0f;

    adj.x -= (90.0f - std::fabs(adj.x)) * 10.0f / 90.0f;

    Vector3 dir = AngleToDirection(adj);

    Vector3 vel = dir * ((throwStrength * 0.7f + 0.3f) * 1115.0f);

    vel.x += playerVelocity.x * 1.25f;
    vel.y += playerVelocity.y * 1.25f;
    vel.z += playerVelocity.z * 1.25f;

    return vel;
}

static void SetActive(bool active)
{
    std::lock_guard<std::mutex> lock(g_prediction.mtx);
    g_prediction.active = active;
}

void UpdateGrenadePrediction(Memory& mem, std::uintptr_t client)
{
    using namespace std::chrono_literals;

    while (true) {
        auto& s = g_Settings.grenadePred;

        if (!s.enabled) {
            SetActive(false);
            std::this_thread::sleep_for(50ms);
            continue;
        }

        uintptr_t localAddr = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
        if (!localAddr) {
            SetActive(false);
            std::this_thread::sleep_for(10ms);
            continue;
        }

        int hp = mem.Read<int>(localAddr + offset::m_iHealth);
        if (hp <= 0) {
            SetActive(false);
            std::this_thread::sleep_for(50ms);
            continue;
        }

        uintptr_t weaponServices = mem.Read<uintptr_t>(localAddr + offset::m_pWeaponServices);
        if (!weaponServices) {
            SetActive(false);
            std::this_thread::sleep_for(10ms);
            continue;
        }

        uint32_t activeWeaponHandle = mem.Read<uint32_t>(weaponServices + offset::m_hActiveWeapon);
        if (!activeWeaponHandle || activeWeaponHandle == 0xFFFFFFFF) {
            SetActive(false);
            std::this_thread::sleep_for(10ms);
            continue;
        }

        uintptr_t entity_list = mem.Read<uintptr_t>(client + offset::dwEntityList);
        if (!entity_list) {
            SetActive(false);
            std::this_thread::sleep_for(10ms);
            continue;
        }

        uint32_t weaponIndex = activeWeaponHandle & 0x7FF;
        uintptr_t listEntry = mem.Read<uintptr_t>(entity_list + 0x8 * (weaponIndex >> 9) + 16);
        if (!listEntry) {
            SetActive(false);
            std::this_thread::sleep_for(10ms);
            continue;
        }

        uintptr_t weapon = mem.Read<uintptr_t>(listEntry + 0x70 * (weaponIndex & 0x1FF));
        if (!weapon) {
            SetActive(false);
            std::this_thread::sleep_for(10ms);
            continue;
        }

        uint16_t weaponIdx = mem.Read<uint16_t>(weapon + offset::m_AttributeManager + offset::m_Item + offset::m_iItemDefinitionIndex);
        GrenadeType gType = static_cast<GrenadeType>(GetGrenadeTypeFromWeapon(weaponIdx));

        if (gType == GRENADE_NONE) {
            SetActive(false);
            std::this_thread::sleep_for(10ms);
            continue;
        }

        bool holdingMouse = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0 ||
                            (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;

        bool shouldPredict = false;

        if (s.mode == 0) {
            shouldPredict = holdingMouse;
        }
        else if (s.mode == 1) {
            shouldPredict = holdingMouse && ((GetAsyncKeyState(s.key) & 0x8000) != 0);
        }

        if (!shouldPredict) {
            SetActive(false);
            std::this_thread::sleep_for(10ms);
            continue;
        }

        float throwStrength = mem.Read<float>(weapon + offset::m_flThrowStrength);

        Vector3 origin = mem.Read<Vector3>(localAddr + offset::m_vOldOrigin);
        Vector3 viewOffset = mem.Read<Vector3>(localAddr + offset::m_vecViewOffset);
        Vector3 startPos = origin + viewOffset;

        Vector3 angles = mem.Read<Vector3>(localAddr + offset::m_angEyeAngles);
        Vector3 velocity = mem.Read<Vector3>(localAddr + offset::m_vecVelocity);

        Vector3 throwVel = CalculateThrowVelocity(angles, throwStrength, velocity);

        GrenadePhysics phys = GetGrenadePhysics(gType);

        Vector3 pos = startPos;
        Vector3 vel = throwVel;
        float dt = CS_TICK_INTERVAL;
        int maxSteps = static_cast<int>(3.0f / dt);
        float groundZ = origin.z - 1.0f;

        std::vector<Vector3> localPath;
        localPath.reserve(maxSteps);

        int bounceCount = 0;
        constexpr int INTERP_STEPS = 10;

        for (int step = 0; step < maxSteps && bounceCount < 10; step++) {
            localPath.push_back(pos);

            vel.z -= phys.gravity * dt;
            Vector3 nextPos = pos + (vel * dt);
            bool collided = false;

            for (int i = 1; i <= INTERP_STEPS; i++) {
                float t = static_cast<float>(i) / INTERP_STEPS;
                Vector3 interp = pos + (nextPos - pos) * t;

                if (interp.z <= groundZ) {
                    localPath.push_back(interp);

                    Vector3 surfaceNormal(0.0f, 0.0f, 1.0f);
                    float normVel = vel.x * surfaceNormal.x + vel.y * surfaceNormal.y + vel.z * surfaceNormal.z;
                    Vector3 velNorm = surfaceNormal * normVel;
                    Vector3 velTang = vel - velNorm;
                    velNorm = velNorm * (-phys.bounce);
                    velTang = velTang * phys.friction;
                    vel = velNorm + velTang;

                    pos = interp + surfaceNormal * 2.0f;
                    collided = true;
                    bounceCount++;
                    break;
                }
            }

            if (!collided) {
                pos = nextPos;
            }

            float speed = std::sqrt(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z);
            if (speed < 0.1f) {
                if (pos.z <= groundZ + 1.0f)
                    break;
            }
        }

        if (pos.z > groundZ) {
            localPath.push_back(pos);
        }

        {
            std::lock_guard<std::mutex> lock(g_prediction.mtx);
            g_prediction.path = std::move(localPath);
            g_prediction.type = gType;
            g_prediction.active = true;
        }

        std::this_thread::sleep_for(std::chrono::microseconds(1000));
    }
}

void RenderGrenadePrediction(Memory& mem, std::uintptr_t client)
{
    std::vector<Vector3> localPath;
    GrenadeType localType = GRENADE_NONE;

    {
        std::lock_guard<std::mutex> lock(g_prediction.mtx);
        if (!g_prediction.active || g_prediction.path.empty())
            return;
        localPath = g_prediction.path;
        localType = g_prediction.type;
    }

    view_matrix_t viewMatrix = mem.Read<view_matrix_t>(client + offset::dwViewMatrix);
    auto draw = ImGui::GetBackgroundDrawList();

    ImU32 pathColor;
    switch (localType) {
    case GRENADE_HE:      pathColor = IM_COL32(255, 120, 50, 220); break;
    case GRENADE_FLASH:   pathColor = IM_COL32(255, 255, 100, 220); break;
    case GRENADE_SMOKE:   pathColor = IM_COL32(100, 200, 255, 220); break;
    case GRENADE_MOLOTOV: pathColor = IM_COL32(255, 80, 50, 220); break;
    case GRENADE_DECOY:   pathColor = IM_COL32(200, 200, 200, 220); break;
    case GRENADE_INC:     pathColor = IM_COL32(255, 60, 30, 220); break;
    default:              pathColor = IM_COL32(255, 255, 255, 220); break;
    }

    // Detect bounce points: dz goes from negative (descending) to positive (ascending)
    std::vector<int> bounceIndices;
    for (size_t i = 2; i < localPath.size(); i++) {
        float dzPrev = localPath[i - 1].z - localPath[i - 2].z;
        float dzCurr = localPath[i].z - localPath[i - 1].z;
        if (dzPrev < -2.0f && dzCurr > 2.0f) {
            bounceIndices.push_back(static_cast<int>(i - 1));
        }
    }

    ImU32 bounceColor = IM_COL32(255, 255, 255, 255);
    ImU32 landingColor = IM_COL32(0, 255, 100, 220);

    ImVec2 prevScreen;
    bool hasPrev = false;
    int bounceIdx = -1;
    if (!bounceIndices.empty())
        bounceIdx = bounceIndices[0];
    Vector3 lastValid;

    for (size_t i = 0; i < localPath.size(); i++) {
        Vector3 wts = localPath[i].WTS(viewMatrix);
        if (!wts.IsValid() || wts.z < 0.01f) {
            hasPrev = false;
            continue;
        }

        ImVec2 cur(wts.x, wts.y);
        bool afterBounce = (bounceIdx >= 0 && static_cast<int>(i) > bounceIdx);

        if (hasPrev) {
            ImU32 col;
            float thick;
            if (afterBounce) {
                col = landingColor;
                thick = 3.5f;
            } else {
                col = pathColor;
                thick = 2.0f;
            }
            draw->AddLine(prevScreen, cur, col, thick);
        }

        if (bounceIdx >= 0 && static_cast<int>(i) == bounceIdx) {
            draw->AddLine(ImVec2(cur.x - 6, cur.y - 6), ImVec2(cur.x + 6, cur.y + 6), bounceColor, 2.5f);
            draw->AddLine(ImVec2(cur.x + 6, cur.y - 6), ImVec2(cur.x - 6, cur.y + 6), bounceColor, 2.5f);
            draw->AddCircle(ImVec2(cur.x, cur.y), 10.0f, bounceColor, 0, 2.0f);
        } else if (i % 12 == 0) {
            draw->AddCircleFilled(ImVec2(cur.x, cur.y), afterBounce ? 4.0f : 3.0f,
                afterBounce ? landingColor : pathColor);
        }

        prevScreen = cur;
        hasPrev = true;
        lastValid = localPath[i];
    }

    Vector3 end = lastValid.WTS(viewMatrix);
    if (end.IsValid() && end.z >= 0.01f) {
        draw->AddCircle(ImVec2(end.x, end.y), 8.0f, landingColor, 0, 2.5f);
        draw->AddCircleFilled(ImVec2(end.x, end.y), 4.0f, landingColor);
        draw->AddCircle(ImVec2(end.x, end.y), 14.0f,
            (landingColor & 0x00FFFFFF) | (80 << 24), 0, 1.5f);
    }

    // Draw predicted landing text after last bounce
    if (bounceIdx >= 0 && lastValid.IsValid()) {
        Vector3 endText = lastValid.WTS(viewMatrix);
        if (endText.IsValid() && endText.z >= 0.01f) {
            char label[32];
            snprintf(label, sizeof(label), "Landing");
            draw->AddText(ImVec2(endText.x - 28, endText.y + 18), landingColor, label);
        }
    }
}
