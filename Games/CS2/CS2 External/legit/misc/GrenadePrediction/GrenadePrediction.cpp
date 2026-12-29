#include "GrenadePrediction.h"

#include <thread>
#include <chrono>
#include <cmath>
#include <mutex>

#include <Windows.h>

#include "../../../cs/offsets/offsets.h"
#include "../../../cs/entity_list.h"
#include "../../../cs/game_globals.h"
#include "../../../cs/vectors/vector.h"
#include "../../vischeck/vischeck_manager.h"
#include "grenade_sim.h"

static grenadesim::Type ToSimType(GrenadeType type)
{
    switch (type) {
    case GRENADE_HE:      return grenadesim::Type::HE;
    case GRENADE_FLASH:   return grenadesim::Type::FLASH;
    case GRENADE_SMOKE:   return grenadesim::Type::SMOKE;
    case GRENADE_MOLOTOV: return grenadesim::Type::MOLOTOV;
    case GRENADE_DECOY:   return grenadesim::Type::DECOY;
    case GRENADE_INC:     return grenadesim::Type::INC;
    default:              return grenadesim::Type::NONE;
    }
}

static GrenadeType GetGrenadeTypeFromWeapon(uint16_t weaponId)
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

static Vector3 CalculateThrowVelocity(const Vector3& viewAngles, float throwStrength,
                                      const Vector3& playerVelocity, Vector3* outDir)
{
    // CS2 native release law (transcribed from the server binary):
    //   factor = 0.3 + 0.7 * strength  (snapped to 0.65 near strength 0.5)
    //   speed  = 675 * factor           (675 = 750 * 0.9, vdata throw velocity)
    //   pitch  = eyePitch - (90 - |eyePitch|) * 10/90   (piecewise +10 deg bias)
    //   yaw    = eyeYaw, unchanged
    float s = throwStrength;
    if (s < 0.0f) s = 0.0f;
    if (s > 1.0f) s = 1.0f;
    float factor = 0.3f + 0.7f * s;
    if (std::fabs(s - 0.5f) <= 0.1f) factor = 0.65f;
    float speed = 675.0f * factor;

    Vector3 adj = viewAngles;

    if (adj.x < -89.0f)
        adj.x += 360.0f;
    else if (adj.x > 89.0f)
        adj.x -= 360.0f;

    adj.x -= (90.0f - std::fabs(adj.x)) * 10.0f / 90.0f;

    Vector3 dir = AngleToDirection(adj);
    if (outDir) *outDir = dir;

    Vector3 vel = dir * speed;

    vel.x += playerVelocity.x * 1.25f;
    vel.y += playerVelocity.y * 1.25f;
    vel.z += playerVelocity.z * 1.25f;

    return vel;
}

static GrenadeInfo g_prediction{};

static void SetActive(bool active)
{
    std::lock_guard<std::mutex> lock(g_prediction.mtx);
    g_prediction.active = active;
}

namespace {

    // Quantized signature of the throw inputs; used to skip re-simulation
    // when nothing changed between frames.
    struct ThrowSignature {
        GrenadeType type;
        float throwStrength;
        float pitch, yaw;
        float ox, oy, oz;
        float vx, vy, vz;
        bool operator==(const ThrowSignature& o) const {
            return type == o.type &&
                std::fabs(throwStrength - o.throwStrength) < 0.001f &&
                std::fabs(pitch - o.pitch) < 0.01f &&
                std::fabs(yaw - o.yaw) < 0.01f &&
                std::fabs(ox - o.ox) < 0.5f &&
                std::fabs(oy - o.oy) < 0.5f &&
                std::fabs(oz - o.oz) < 0.5f &&
                std::fabs(vx - o.vx) < 1.0f &&
                std::fabs(vy - o.vy) < 1.0f &&
                std::fabs(vz - o.vz) < 1.0f;
        }
    };
}

void UpdateGrenadePrediction(Memory& mem, std::uintptr_t client)
{
    using namespace std::chrono_literals;

    ThrowSignature lastSig{};
    bool hasLastSig = false;
    auto lastSimTime = std::chrono::steady_clock::time_point{};

    while (true) {
        auto& s = g_Settings.grenadePred;

        if (!s.enabled) {
            SetActive(false);
            hasLastSig = false;
            std::this_thread::sleep_for(50ms);
            continue;
        }

        // Keep the collision map up to date even if the ESP thread is idle
        // (throttled: the map name is only re-read a few times per second).
        static auto lastVisUpdate = std::chrono::steady_clock::time_point{};
        auto now = std::chrono::steady_clock::now();
        if (now - lastVisUpdate > std::chrono::milliseconds(250)) {
            lastVisUpdate = now;
            VisCheck_Update(mem, client);
        }

        uintptr_t localAddr = GameGlobals::GetLocalPawn(mem, client);
        if (!localAddr) {
            SetActive(false);
            hasLastSig = false;
            std::this_thread::sleep_for(10ms);
            continue;
        }

        int hp = mem.Read<int>(localAddr + offset::m_iHealth);
        if (hp <= 0) {
            SetActive(false);
            hasLastSig = false;
            std::this_thread::sleep_for(50ms);
            continue;
        }

        uintptr_t weaponServices = mem.Read<uintptr_t>(localAddr + offset::m_pWeaponServices);
        if (!weaponServices) {
            SetActive(false);
            hasLastSig = false;
            std::this_thread::sleep_for(10ms);
            continue;
        }

        uint32_t activeWeaponHandle = mem.Read<uint32_t>(weaponServices + offset::m_hActiveWeapon);
        if (!activeWeaponHandle || activeWeaponHandle == 0xFFFFFFFF) {
            SetActive(false);
            hasLastSig = false;
            std::this_thread::sleep_for(10ms);
            continue;
        }

        uintptr_t entity_list = GameGlobals::GetEntityList(mem, client);
        if (!entity_list) {
            SetActive(false);
            hasLastSig = false;
            std::this_thread::sleep_for(10ms);
            continue;
        }

        uintptr_t weapon = EntityList::GetEntityFromHandle(mem, entity_list, activeWeaponHandle);
        if (!weapon) {
            SetActive(false);
            hasLastSig = false;
            std::this_thread::sleep_for(10ms);
            continue;
        }

        uint16_t weaponIdx = mem.Read<uint16_t>(weapon + offset::m_AttributeManager + offset::m_Item + offset::m_iItemDefinitionIndex);
        GrenadeType gType = GetGrenadeTypeFromWeapon(weaponIdx);

        if (gType == GRENADE_NONE) {
            SetActive(false);
            hasLastSig = false;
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
            // Hold mode with no key bound behaves like "always" so the
            // feature works without extra configuration.
            shouldPredict = holdingMouse &&
                (s.key == ImGuiKey_None || (GetAsyncKeyState(s.key) & 0x8000) != 0);
        }
        else {
            shouldPredict = holdingMouse;
        }

        if (!shouldPredict) {
            SetActive(false);
            hasLastSig = false;
            std::this_thread::sleep_for(10ms);
            continue;
        }

        float throwStrength = mem.Read<float>(weapon + offset::m_flThrowStrength);

        Vector3 origin = mem.Read<Vector3>(localAddr + offset::m_vOldOrigin);
        Vector3 viewOffset = mem.Read<Vector3>(localAddr + offset::m_vecViewOffset);
        Vector3 startPos = origin + viewOffset;

        Vector3 angles = mem.Read<Vector3>(localAddr + offset::m_angEyeAngles);
        Vector3 velocity = mem.Read<Vector3>(localAddr + offset::m_vecVelocity);

        ThrowSignature sig{ gType, throwStrength, angles.x, angles.y,
                            origin.x, origin.y, origin.z,
                            velocity.x, velocity.y, velocity.z };

        // Skip re-simulation when the throw inputs haven't meaningfully changed.
        if (hasLastSig && sig == lastSig) {
            SetActive(true);
            std::this_thread::sleep_for(std::chrono::microseconds(2000));
            continue;
        }

        // Throttle: a full sim costs ~190 raycasts against the map mesh —
        // on huge maps (cache/inferno) re-simming every input change tanks
        // FPS. 30 Hz is plenty for a prediction line.
        auto simNow = std::chrono::steady_clock::now();
        if (hasLastSig && simNow - lastSimTime < std::chrono::milliseconds(33)) {
            SetActive(true);
            std::this_thread::sleep_for(std::chrono::microseconds(2000));
            continue;
        }
        lastSig = sig;
        hasLastSig = true;
        lastSimTime = simNow;

        Vector3 throwDir;
        Vector3 throwVel = CalculateThrowVelocity(angles, throwStrength, velocity, &throwDir);

        bool useMap = VisCheck_HasMap();
        float fallbackGroundZ = origin.z - 1.0f;

        // Native spawn law: the source point is the eye position with z
        // lowered by 12 * (1 - strength); a 22u forward sweep with a small
        // hull then places the nade 6u before the sweep end (~16u ahead
        // when unobstructed).
        float sClamped = throwStrength;
        if (sClamped < 0.0f) sClamped = 0.0f;
        if (sClamped > 1.0f) sClamped = 1.0f;
        Vector3 spawnSrc = startPos;
        spawnSrc.z -= 12.0f * (1.0f - sClamped);

        unsigned long long skipMeshes = grenadesim::ProjectileSkipMaskForMap(VisCheck_GetCurrentMap());
        float clipEdge = grenadesim::ProjectileClipEdgeForMap(VisCheck_GetCurrentMap());

        float fwdDist = 16.0f;
        if (useMap) {
            float hit = 0.0f;
            Vector3 hitN;
            if (VisCheck_Raycast(spawnSrc, throwDir, 22.0f, hit, &hitN, nullptr, skipMeshes, clipEdge) && hit < 22.0f)
                fwdDist = (std::max)(0.0f, hit - 6.0f);
        }
        Vector3 spawnPos = spawnSrc + (throwDir * fwdDist);

        grenadesim::SimResult sim = grenadesim::Simulate(
            spawnPos, throwVel, ToSimType(gType), useMap, fallbackGroundZ, skipMeshes, clipEdge);

        {
            std::lock_guard<std::mutex> lock(g_prediction.mtx);
            g_prediction.path = std::move(sim.path);
            g_prediction.bounceIndices = std::move(sim.bounceIndices);
            g_prediction.detonationPos = sim.detonationPos;
            g_prediction.detonationTime = sim.detonationTime;
            g_prediction.hasDetonation = sim.hasDetonation;
            g_prediction.detonationIsIgnite = sim.detonationIsIgnite;
            g_prediction.type = gType;
            g_prediction.active = true;

            // Diagnostics
            g_prediction.dbgStrength = throwStrength;
            g_prediction.dbgSpeed = grenadesim::VecLen(throwVel);
            g_prediction.dbgSpawn = spawnPos;
            g_prediction.dbgAngles = angles;
            g_prediction.dbgMap = useMap;
            g_prediction.dbgMesh = sim.firstCollisionMesh;
            g_prediction.dbgPathSize = static_cast<int>(g_prediction.path.size());
            g_prediction.dbgApex = spawnPos;
            for (const auto& p : g_prediction.path)
                if (p.z > g_prediction.dbgApex.z) g_prediction.dbgApex = p;
            g_prediction.dbgHasBounce = !g_prediction.bounceIndices.empty();
            if (g_prediction.dbgHasBounce) {
                int bi = g_prediction.bounceIndices.front();
                if (bi >= 0 && bi < static_cast<int>(g_prediction.path.size()))
                    g_prediction.dbgFirstBounce = g_prediction.path[bi];
            }
        }

        std::this_thread::sleep_for(std::chrono::microseconds(1000));
    }
}

void RenderGrenadePrediction(Memory& mem, std::uintptr_t client)
{
    std::vector<Vector3> localPath;
    std::vector<int> localBounces;
    Vector3 localDetPos{};
    float localDetTime = 0.0f;
    bool localHasDet = false;
    bool localDetIgnite = false;
    GrenadeType localType = GRENADE_NONE;
    float dbgStrength = 0.0f, dbgSpeed = 0.0f;
    Vector3 dbgSpawn{}, dbgAngles{}, dbgApex{}, dbgFirstBounce{};
    bool dbgHasBounce = false, dbgMap = false;
    int dbgPathSize = 0, dbgMesh = -1;

    {
        std::lock_guard<std::mutex> lock(g_prediction.mtx);
        if (!g_prediction.active || g_prediction.path.empty())
            return;
        localPath = g_prediction.path;
        localBounces = g_prediction.bounceIndices;
        localDetPos = g_prediction.detonationPos;
        localDetTime = g_prediction.detonationTime;
        localHasDet = g_prediction.hasDetonation;
        localDetIgnite = g_prediction.detonationIsIgnite;
        localType = g_prediction.type;
        dbgStrength = g_prediction.dbgStrength;
        dbgSpeed = g_prediction.dbgSpeed;
        dbgSpawn = g_prediction.dbgSpawn;
        dbgAngles = g_prediction.dbgAngles;
        dbgApex = g_prediction.dbgApex;
        dbgFirstBounce = g_prediction.dbgFirstBounce;
        dbgHasBounce = g_prediction.dbgHasBounce;
        dbgMap = g_prediction.dbgMap;
        dbgPathSize = g_prediction.dbgPathSize;
        dbgMesh = g_prediction.dbgMesh;
    }

    view_matrix_t viewMatrix = GameGlobals::GetViewMatrix(mem, client);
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

    ImU32 bounceColor = IM_COL32(255, 255, 255, 255);
    ImU32 landingColor = IM_COL32(0, 255, 100, 220);
    ImU32 detColor = IM_COL32(255, 60, 60, 230);

    // Fast lookup: is this path index a bounce point?
    auto isBounce = [&](int idx) {
        for (int b : localBounces) if (b == idx) return true;
        return false;
    };

    ImVec2 prevScreen;
    bool hasPrev = false;
    Vector3 lastValid;

    for (size_t i = 0; i < localPath.size(); i++) {
        Vector3 wts = localPath[i].WTS(viewMatrix);
        if (!wts.IsValid() || wts.z < 0.01f) {
            hasPrev = false;
            continue;
        }

        ImVec2 cur(wts.x, wts.y);
        bool bounced = isBounce(static_cast<int>(i));

        if (hasPrev) {
            // Segment after the last bounce is the "landing" portion.
            bool afterFirstBounce = !localBounces.empty() && static_cast<int>(i) > localBounces.front();
            ImU32 col = afterFirstBounce ? landingColor : pathColor;
            float thick = afterFirstBounce ? 3.0f : 2.0f;
            draw->AddLine(prevScreen, cur, col, thick);
        }

        if (bounced) {
            draw->AddCircle(ImVec2(cur.x, cur.y), 10.0f, bounceColor, 0, 2.0f);
            draw->AddLine(ImVec2(cur.x - 6, cur.y - 6), ImVec2(cur.x + 6, cur.y + 6), bounceColor, 2.5f);
            draw->AddLine(ImVec2(cur.x + 6, cur.y - 6), ImVec2(cur.x - 6, cur.y + 6), bounceColor, 2.5f);
        }
        else if (i % 12 == 0) {
            draw->AddCircleFilled(ImVec2(cur.x, cur.y), 3.0f, pathColor);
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

    // Detonation / ignition marker.
    if (localHasDet) {
        Vector3 det = localDetPos.WTS(viewMatrix);
        if (det.IsValid() && det.z >= 0.01f) {
            ImVec2 c(det.x, det.y);
            draw->AddCircle(c, 9.0f, detColor, 0, 2.5f);
            draw->AddCircleFilled(c, 4.5f, detColor);
            draw->AddCircle(c, 15.0f, (detColor & 0x00FFFFFF) | (70 << 24), 0, 1.5f);

            char label[48];
            if (grenadesim::IsTimedFuse(ToSimType(localType))) {
                snprintf(label, sizeof(label), "BOOM %.1fs", localDetTime);
            }
            else if (grenadesim::IsFire(ToSimType(localType))) {
                snprintf(label, sizeof(label), localDetIgnite ? "IGNITE" : "DUD");
            }
            else {
                snprintf(label, sizeof(label), "LAND");
            }
            draw->AddText(ImVec2(det.x - 24, det.y + 18), detColor, label);
        }
    }

    // ---- Temporary diagnostics (remove once the trajectory bug is fixed) ----
    // DEBUG: comentado para el release — descomentar si hay que diagnosticar.
#if 0
    {
        const ImU32 dbgCol = IM_COL32(140, 255, 90, 255);
        const ImU32 dbgShadow = IM_COL32(0, 0, 0, 220);
        char buf[256];
        float y = 380.0f;
        auto dbgLine = [&](const char* text) {
            draw->AddText(ImVec2(22, y + 1), dbgShadow, text);
            draw->AddText(ImVec2(20, y), dbgCol, text);
            y += 15.0f;
        };
        snprintf(buf, sizeof(buf),
            "str=%.2f spd=%.0f map=%d pts=%d bm=%d",
            dbgStrength, dbgSpeed, dbgMap ? 1 : 0, dbgPathSize, dbgMesh);
        dbgLine(buf);
        snprintf(buf, sizeof(buf), "spawn=(%.0f %.0f %.0f) apexZ=%.0f",
            dbgSpawn.x, dbgSpawn.y, dbgSpawn.z, dbgApex.z);
        dbgLine(buf);
        snprintf(buf, sizeof(buf), "ang=(%.1f %.1f) bounce1=(%.0f %.0f %.0f)",
            dbgAngles.x, dbgAngles.y,
            dbgFirstBounce.x, dbgFirstBounce.y, dbgFirstBounce.z);
        dbgLine(buf);
    }
#endif
}
