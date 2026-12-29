#define NOMINMAX
#include <thread>
#include <algorithm>
#include <chrono>
#include <cmath>
#include "SemiRage.h"
#include "../aimbot.h"
#include "../../vischeck/vischeck_manager.h"
#include "../../../cs/vectors/vector.h"
#include "../../../cs/offsets/offsets.h"
#include "../../../cs/entity_list.h"
#include "../../../cs/bone.hpp"

// ── Constantes ────────────────────────────────────────────────────
static constexpr float FIRE_SPEED_THRESH = 1.0f;    // velocidad para disparar
static constexpr int   TRACK_TICK_US = 4000;
static constexpr float AIM_DEADZONE_PX = 1.5f;
static constexpr float STOP_DIR_THRESH = 20.0f;   // umbral para freno direccional
static constexpr float MOUSE_YAW = 0.022f;        // m_yaw por defecto de CS2 (deg/count)
static constexpr float MOUSE_YAW_RAD = MOUSE_YAW * (3.14159265f / 180.0f);
static constexpr float AIM_GAIN = 0.7f;           // fracción del error por tick: amortigua overshoot

// ── Sensibilidad ──────────────────────────────────────────────────
static float GetSemiRageSensitivity(Memory& mem, std::uintptr_t client)
{
    // Cached ~500ms: AimAtWorldPos corre a ~500Hz y esto cuesta 2 RPMs.
    static float cached = 0.0f;
    static auto lastRead = std::chrono::steady_clock::time_point();
    const auto now = std::chrono::steady_clock::now();
    if (cached > 0.0f &&
        std::chrono::duration_cast<std::chrono::milliseconds>(now - lastRead).count() < 500) {
        return cached;
    }

    float result = 0.0f;
    if (g_Settings.semiRage.autoSensitivity &&
        offset::dwSensitivity && offset::dwSensitivity_sensitivity)
    {
        uintptr_t sensPtr = mem.Read<uintptr_t>(client + offset::dwSensitivity);
        if (sensPtr)
        {
            float sens = mem.Read<float>(sensPtr + offset::dwSensitivity_sensitivity);
            // Rango sano: un offset stale puede devolver basura (p.ej. HP o
            // un puntero como float) -> counts ~0 y la cámara se congela.
            if (sens > 0.01f && sens <= 30.0f && std::isfinite(sens))
                result = sens;
        }
    }
    if (result <= 0.0f) {
        float s = g_Settings.semiRage.sensitivity;
        result = (s > 0.0001f && std::isfinite(s)) ? s : 1.0f;
    }

    cached = result;
    lastRead = now;
    return cached;
}

// ── Helpers de visibilidad ─────────────────────────────────────────
static Vector3 GetLocalEye(Memory& mem, uintptr_t localAddr)
{
    Vector3 localOrigin = mem.Read<Vector3>(localAddr + offset::m_vOldOrigin);
    Vector3 viewOffset = offset::m_vecViewOffset
        ? mem.Read<Vector3>(localAddr + offset::m_vecViewOffset)
        : Vector3(0.0f, 0.0f, 64.0f);
    return localOrigin + viewOffset;
}

static bool IsTargetVisible(Memory& mem, uintptr_t localAddr, uintptr_t pawn)
{
    if (!VisCheck_HasMap()) {
        // Sin mapa cargado usamos el spotted del motor.
        return mem.Read<bool>(pawn + offset::m_entitySpottedState + offset::m_bSpotted);
    }

    Vector3 localEye = GetLocalEye(mem, localAddr);

    uint64_t gameScene = mem.Read<uint64_t>(pawn + offset::m_pGameSceneNode);
    uint64_t boneArray = gameScene ? mem.Read<uint64_t>(gameScene + offset::m_modelState + 0x80) : 0;
    Vector3 targetOrigin = mem.Read<Vector3>(pawn + offset::m_vOldOrigin);

    if (boneArray) {
        static constexpr int checkBones[] = {
            bones::head, bones::neck, bones::chest, bones::pelvis,
            bones::left_arm, bones::right_arm,
            bones::left_knee, bones::right_knee
        };
        for (int b : checkBones) {
            Vector3 bonePos = mem.Read<Vector3>(boneArray + b * 32);
            if (bonePos.IsValid() && bonePos.DistTo(targetOrigin) < 150.0f) {
                // Cached ~50ms: CanSemiRageFire corre cada tick mientras se
                // esta frenado (~250Hz); sin cache son ~10 traces frescos/tick.
                if (VisCheck_IsVisibleCached(localEye, bonePos, 50))
                    return true;
            }
        }
    }

    return VisCheck_IsVisibleCached(localEye, targetOrigin + Vector3(0.0f, 0.0f, 64.0f), 50) ||
           VisCheck_IsVisibleCached(localEye, targetOrigin + Vector3(0.0f, 0.0f, 40.0f), 50);
}

// Auto-wall: true cuando el ojo local alcanza al objetivo atravesando solo
// superficies penetrables con daño estimado suficiente. Requiere
// g_Settings.semiRage.autoWall activo.
static bool IsTargetPenetrable(Memory& mem, uintptr_t localAddr, uintptr_t pawn, uint16_t weaponId)
{
    if (!VisCheck_HasMap() || !g_Settings.semiRage.autoWall || weaponId == 0)
        return false;

    const float minDmg = g_Settings.semiRage.minWallbangDamage;
    Vector3 localEye = GetLocalEye(mem, localAddr);

    uint64_t gameScene = mem.Read<uint64_t>(pawn + offset::m_pGameSceneNode);
    uint64_t boneArray = gameScene ? mem.Read<uint64_t>(gameScene + offset::m_modelState + 0x80) : 0;
    Vector3 targetOrigin = mem.Read<Vector3>(pawn + offset::m_vOldOrigin);

    vischeck::VisPenetrationInfo pinfo;
    if (boneArray) {
        Vector3 head = mem.Read<Vector3>(boneArray + bones::head * 32);
        if (head.IsValid() && head.DistTo(targetOrigin) < 150.0f &&
            VisCheck_EstimateHitDamage(weaponId, localEye, head, &pinfo) >= minDmg)
            return true;
    }

    const Vector3 chest = targetOrigin + Vector3(0.0f, 0.0f, 64.0f);
    const Vector3 stomach = targetOrigin + Vector3(0.0f, 0.0f, 40.0f);
    return VisCheck_EstimateHitDamage(weaponId, localEye, chest, &pinfo) >= minDmg ||
           VisCheck_EstimateHitDamage(weaponId, localEye, stomach, &pinfo) >= minDmg;
}

static bool CanSemiRageFire(Memory& mem, uintptr_t localAddr, uintptr_t pawn, uint16_t weaponId)
{
    // Sin mapa no podemos saber si hay pared; confiamos en que la mira esta sobre el
    // objetivo (onTarget / m_iIDEntIndex), que es el sistema default.
    if (!VisCheck_HasMap())
        return true;

    // Con mapa: disparamos si es visible, o si auto-wall alcanza el objetivo.
    if (IsTargetVisible(mem, localAddr, pawn))
        return true;
    return IsTargetPenetrable(mem, localAddr, pawn, weaponId);
}

// ── Funciones de freno direccional ─────────────────────────────────
// Bitmask de counter-keys mantenidas. Antes se reenviaba SendInput cada
// tick (~1000/s redundantes); ahora solo se envian los cambios.
// Orden de bits: W=1, A=2, S=4, D=8.
static int  g_autoStopMask = 0;
static constexpr WORD kMoveKeys[4] = { 'W', 'A', 'S', 'D' };

static void AutoStop_ReleaseAll()
{
    INPUT inp[4] = {};
    for (int i = 0; i < 4; i++) {
        inp[i].type = INPUT_KEYBOARD;
        inp[i].ki.wVk = kMoveKeys[i];
        inp[i].ki.dwFlags = KEYEVENTF_KEYUP;
    }
    SendInput(4, inp, sizeof(INPUT));
    g_autoStopMask = 0;
}

static void AutoStop_SetKeys(int desiredMask)
{
    if (desiredMask == g_autoStopMask) return;

    INPUT inputs[8] = {};
    int n = 0;
    for (int i = 0; i < 4; i++) {
        bool want = (desiredMask >> i) & 1;
        bool have = (g_autoStopMask >> i) & 1;
        if (want == have) continue;

        inputs[n].type = INPUT_KEYBOARD;
        inputs[n].ki.wVk = kMoveKeys[i];
        inputs[n].ki.dwFlags = want ? 0 : KEYEVENTF_KEYUP;
        n++;
    }

    if (n > 0)
        SendInput(n, inputs, sizeof(INPUT));

    g_autoStopMask = desiredMask;
}

static void AutoStop_Directional(Memory& mem, uintptr_t localAddr)
{
    Vector3 vel = mem.Read<Vector3>(localAddr + offset::m_vecVelocity);
    Vector3 eyeAng = mem.Read<Vector3>(localAddr + offset::m_angEyeAngles);

    float yaw = eyeAng.y * (3.14159265f / 180.0f);
    float fwdX = cosf(yaw);
    float fwdY = sinf(yaw);
    float rightX = sinf(yaw);
    float rightY = -cosf(yaw);

    float fwdSpeed = vel.x * fwdX + vel.y * fwdY;
    float rightSpeed = vel.x * rightX + vel.y * rightY;

    int mask = 0;
    if (fwdSpeed > STOP_DIR_THRESH)       mask |= (1 << 2); // avanzando -> S
    else if (fwdSpeed < -STOP_DIR_THRESH) mask |= (1 << 0); // retrocediendo -> W
    if (rightSpeed > STOP_DIR_THRESH)     mask |= (1 << 1); // strafe der -> A
    else if (rightSpeed < -STOP_DIR_THRESH) mask |= (1 << 3); // strafe izq -> D

    AutoStop_SetKeys(mask);
}

// ── Puntería en pantalla ───────────────────────────────────────────
static bool AimAtWorldPos(Memory& mem, std::uintptr_t client, uintptr_t localAddr,
    const Vector3& targetWorld, const view_matrix_t& viewMatrix)
{
    Vector3 scr = targetWorld.WTS(viewMatrix);
    if (!scr.IsValid() || scr.z < 0.01f) return false;

    float cx = g_Settings.screen.width * 0.5f;
    float cy = g_Settings.screen.height * 0.5f;
    float dx = scr.x - cx;
    float dy = scr.y - cy;

    float sensitivity = GetSemiRageSensitivity(mem, client);

    // Aumentamos la zona muerta con la sensibilidad para evitar vibración
    // cuando el movimiento mínimo del mouse (1 count) supera el umbral.
    // Cap: una sensibilidad mal leída no debe congelar la mira.
    float deadzone = std::min(std::max(AIM_DEADZONE_PX, sensitivity * 0.3f), 12.0f);
    if (sqrtf(dx * dx + dy * dy) < deadzone) return false;

    // Leer FOV para convertir píxeles a ángulos de forma precisa.
    // Cached ~250ms: corre a ~500Hz y el FOV solo cambia al escopear.
    static float cachedFov = 0.0f;
    static auto lastFovRead = std::chrono::steady_clock::time_point();
    const auto fovNow = std::chrono::steady_clock::now();
    if (cachedFov <= 0.0f ||
        std::chrono::duration_cast<std::chrono::milliseconds>(fovNow - lastFovRead).count() >= 250) {
        float fov = 90.0f;
        if (offset::m_iFOV) {
            float fovRead = mem.Read<float>(localAddr + offset::m_iFOV);
            if (fovRead > 10.0f && fovRead < 150.0f) fov = fovRead;
        }
        cachedFov = fov;
        lastFovRead = fovNow;
    }
    const float fov = cachedFov;

    const float halfWidth = g_Settings.screen.width * 0.5f;
    const float halfFovRad = (fov * 0.5f) * (3.14159265f / 180.0f);
    const float tanHalfFov = tanf(halfFovRad);

    // Ángulos exactos desde el centro de pantalla hasta el objetivo.
    float dYawRad = atan2f(dx * tanHalfFov, halfWidth);
    float dPitchRad = atan2f(dy * tanHalfFov, halfWidth);

    // Convertir ángulos a counts de mouse. Mismo factor en ambos ejes:
    // en la práctica el pitch effective por count resulta igual al yaw
    // (usar m_pitch=0.011 duplicaba los counts y la vertical oscilaba).
    // AIM_GAIN < 1 amortigua el overshoot en ambos ejes.
    float countsX = (dYawRad / (sensitivity * MOUSE_YAW_RAD)) * AIM_GAIN;
    float countsY = (dPitchRad / (sensitivity * MOUSE_YAW_RAD)) * AIM_GAIN;

    // Limitar a la velocidad máxima configurada para evitar overshoot/shake.
    float maxAngleRad = g_Settings.semiRage.maxAimAnglePerTick * (3.14159265f / 180.0f);
    float maxCounts = maxAngleRad / (sensitivity * MOUSE_YAW_RAD);
    countsX = std::clamp(countsX, -maxCounts, maxCounts);
    countsY = std::clamp(countsY, -maxCounts, maxCounts);

    // move_mouse trunca a LONG: acumular el resto para no perder fracciones.
    static float remX = 0.0f, remY = 0.0f;
    remX += countsX;
    remY += countsY;
    const int mx = static_cast<int>(remX);
    const int my = static_cast<int>(remY);
    remX -= static_cast<float>(mx);
    remY -= static_cast<float>(my);
    if (mx == 0 && my == 0) return true;

    move_mouse({ static_cast<float>(mx), static_cast<float>(my) });
    return true;
}

// Velocidad de bala por arma (units/s, ~m/s * 39.37). Solo afecta el lead
// de predicción; entre armas de la misma clase la diferencia es menor que
// el radio de la cabeza, así que la tabla es deliberadamente simple.
static float WeaponBulletSpeed(uint16_t id)
{
    switch (id) {
    case 1:  return 30000.f; // deagle
    case 64: return 28000.f; // revolver
    case 9:  // awp
    case 11: // g3sg1
    case 38: // scar-20
    case 40: return 35000.f; // ssg 08
    case 14: // m249
    case 28: return 25000.f; // negev
    case 25: // xm1014
    case 27: // mag-7
    case 29: // sawed-off
    case 35: return 20000.f; // nova
    case 7:  // ak-47
    case 8:  // aug
    case 10: // famas
    case 13: // galil ar
    case 16: // m4a4
    case 39: return 30000.f; // sg 553
    case 60: return 30000.f; // m4a1-s
    default: return 28000.f; // pistols / smgs
    }
}

// ── Predicción de cabeza ────────────────────────────────────────────
// Lead por tiempo de vuelo real de la bala: el enemigo se mueve durante el
// trayecto. La velocidad LOCAL no interviene: el punto de mira está en
// world-space y la view matrix ya refleja tu movimiento; restarla (como
// hacía la versión original) desplazaba el aim ~10u al correr -> la mira
// nunca caía en la cabeza y onTarget/auto-stop no se activaban.
static Vector3 GetPredictedHead(
    Memory& mem,
    uintptr_t lockedPawn,
    uint64_t  ba,
    uintptr_t localAddr,
    uint16_t  weaponId)
{
    Vector3 headRaw  = mem.Read<Vector3>(ba + bones::head * 32);
    Vector3 enemyVel = mem.Read<Vector3>(lockedPawn + offset::m_vecVelocity);
    Vector3 localPos = mem.Read<Vector3>(localAddr + offset::m_vOldOrigin);

    float dx = headRaw.x - localPos.x;
    float dy = headRaw.y - localPos.y;
    float dz = headRaw.z - localPos.z;
    float dist = sqrtf(dx * dx + dy * dy + dz * dz);

    float tFlight = dist / WeaponBulletSpeed(weaponId);
    if (tFlight > 0.35f) tFlight = 0.35f;

    return Vector3(headRaw.x + enemyVel.x * tFlight,
                   headRaw.y + enemyVel.y * tFlight,
                   headRaw.z + enemyVel.z * tFlight);
}

// ── Regreso al origen del peek ─────────────────────────────────────
static void AutoPeek_ReturnToOrigin(Memory& mem, uintptr_t localAddr, Vector3 peekOrigin)
{
    auto peekStart = std::chrono::steady_clock::now();

    while (true) {
        long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - peekStart).count();
        if (ms > 2000LL) break;

        Vector3 curPos = mem.Read<Vector3>(localAddr + offset::m_vOldOrigin);
        float   pdx = peekOrigin.x - curPos.x;
        float   pdy = peekOrigin.y - curPos.y;
        float   pdist = sqrtf(pdx * pdx + pdy * pdy);
        if (pdist < 30.0f) break;

        Vector3 eyeAng = mem.Read<Vector3>(localAddr + offset::m_angEyeAngles);
        float   yaw = eyeAng.y * (3.14159265f / 180.0f);
        float   fwdDot = (pdx * cosf(yaw) + pdy * sinf(yaw)) / pdist;
        float   rightDot = (pdx * sinf(yaw) - pdy * cosf(yaw)) / pdist;

        INPUT fwdIn[2] = {};
        fwdIn[0].type = fwdIn[1].type = INPUT_KEYBOARD;
        fwdIn[0].ki.wVk = 'W'; fwdIn[1].ki.wVk = 'S';
        fwdIn[0].ki.dwFlags = (fwdDot > 0.3f) ? 0 : KEYEVENTF_KEYUP;
        fwdIn[1].ki.dwFlags = (fwdDot < -0.3f) ? 0 : KEYEVENTF_KEYUP;
        SendInput(2, fwdIn, sizeof(INPUT));

        INPUT latIn[2] = {};
        latIn[0].type = latIn[1].type = INPUT_KEYBOARD;
        latIn[0].ki.wVk = 'D'; latIn[1].ki.wVk = 'A';
        latIn[0].ki.dwFlags = (rightDot > 0.3f) ? 0 : KEYEVENTF_KEYUP;
        latIn[1].ki.dwFlags = (rightDot < -0.3f) ? 0 : KEYEVENTF_KEYUP;
        SendInput(2, latIn, sizeof(INPUT));

        std::this_thread::sleep_for(std::chrono::microseconds(8000));
    }

    AutoStop_ReleaseAll();
}

// ── MAIN LOOP ──────────────────────────────────────────────────────
void HandleSemiRage(Memory& mem, std::uintptr_t client)
{
    bool      toggleState = false;
    bool      toggleKeyPrev = false;
    uintptr_t lockedPawn = 0;
    bool      stopKeysHeld = false;

    bool    peekMarked = false;
    bool    peekKeyPrev = false;
    Vector3 peekOrigin = {};

    // Arma actual cacheada ~250ms para los chequeos de penetración.
    uint16_t semiWeaponId = 0;
    auto     lastWeaponRead = std::chrono::steady_clock::time_point();

    while (true)
    {
        // ── 1. Chequeo de desactivación general ──────────────────
        if (!g_Settings.semiRage.enabled) {
            if (stopKeysHeld) { AutoStop_ReleaseAll(); stopKeysHeld = false; }
            lockedPawn = 0;
            peekMarked = false;
            peekOrigin = {};
            g_Settings.semiRage.peekActiveState = false;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        // ── 2. Leer peek key ─────────────────────────────────────
        bool peekKeyNow = (g_Settings.semiRage.peekKey != ImGuiKey_None)
            ? (GetAsyncKeyState(g_Settings.semiRage.peekKey) & 0x8000) != 0
            : false;

        const bool peekEnabled = g_Settings.semiRage.autoPeek &&
            g_Settings.semiRage.peekKey != ImGuiKey_None;

        // ── Lógica del AutoPeek según modo ───────────────────────
        if (peekEnabled) {
            if (g_Settings.semiRage.peekMode == AutoPeekMode::Hold) {
                // Modo Hold: marcado solo mientras la tecla está presionada
                if (peekKeyNow && !peekMarked) {
                    uintptr_t la = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
                    if (la) {
                        peekOrigin = mem.Read<Vector3>(la + offset::m_vOldOrigin);
                        peekMarked = true;
                        g_Settings.semiRage.peekActiveState = true;
                    }
                }
                else if (!peekKeyNow && peekMarked) {
                    // Se soltó la tecla: limpiar todo
                    peekMarked = false;
                    peekOrigin = {};
                    g_Settings.semiRage.peekActiveState = false;
                }
                // Si la tecla sigue presionada y ya está marcado, no se hace nada
            }
            else { // Modo Toggle
                if (peekKeyNow && !peekKeyPrev) {
                    // Flanco de subida de la tecla
                    if (!peekMarked) {
                        uintptr_t la = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
                        if (la) {
                            peekOrigin = mem.Read<Vector3>(la + offset::m_vOldOrigin);
                            peekMarked = true;
                            g_Settings.semiRage.peekActiveState = true;
                        }
                    }
                    else {
                        // Si ya estaba marcado, se desmarca manualmente
                        peekMarked = false;
                        peekOrigin = {};
                        g_Settings.semiRage.peekActiveState = false;
                    }
                }
            }
        }
        peekKeyPrev = peekKeyNow;

        // ── 3. Activación del semi-rage ──────────────────────────
        bool shouldActivate = false;
        switch (g_Settings.semiRage.mode) {
        case SemiRageMode::Hold:
            shouldActivate = (GetAsyncKeyState(g_Settings.semiRage.key) & 0x8000) != 0;
            break;
        case SemiRageMode::Toggle:
            // Edge-triggered: sin previous_down, mantener la tecla >200ms
            // alternaba ON/OFF/ON y el semi-rage parpadeaba.
            {
                const bool keyDown = (GetAsyncKeyState(g_Settings.semiRage.key) & 0x8000) != 0;
                if (keyDown && !toggleKeyPrev)
                    toggleState = !toggleState;
                toggleKeyPrev = keyDown;
            }
            shouldActivate = toggleState;
            break;
        }

        if (!shouldActivate) {
            if (stopKeysHeld) { AutoStop_ReleaseAll(); stopKeysHeld = false; }
            lockedPawn = 0;
            toggleKeyPrev = (GetAsyncKeyState(g_Settings.semiRage.key) & 0x8000) != 0;
            g_Settings.semiRage.peekActiveState = false;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        // ── 4. Jugador local ─────────────────────────────────────
        uintptr_t localAddr = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
        if (!localAddr) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }
        if (mem.Read<int>(localAddr + offset::m_iHealth) <= 0) {
            if (stopKeysHeld) { AutoStop_ReleaseAll(); stopKeysHeld = false; }
            lockedPawn = 0;
            // En Hold, al morir soltamos el peek (porque no hay nueva posición)
            peekMarked = false;
            peekOrigin = {};
            g_Settings.semiRage.peekActiveState = false;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        // ── 5. Contexto de la partida ────────────────────────────
        uintptr_t     entityList = mem.Read<uintptr_t>(client + offset::dwEntityList);
        int           localTeam = mem.Read<int>(localAddr + offset::m_iTeamNum);
        view_matrix_t viewMatrix = mem.Read<view_matrix_t>(client + offset::dwViewMatrix);
        const auto    tickNow = std::chrono::steady_clock::now();
        if (std::chrono::duration_cast<std::chrono::milliseconds>(tickNow - lastWeaponRead).count() >= 250) {
            semiWeaponId = GetCurrentWeaponIndex(mem, client, localAddr);
            lastWeaponRead = tickNow;
        }

        float screenCX = g_Settings.screen.width * 0.5f;
        float screenCY = g_Settings.screen.height * 0.5f;
        float maxFOV = sqrtf(screenCX * screenCX + screenCY * screenCY);

        // ── 6. Validar locked pawn ──────────────────────────────
        // La mira siempre sigue al objetivo; solo filtramos por muerte o mismo equipo.
        if (lockedPawn != 0) {
            // int, no uint16: una health negativa (muerto) como -1 leida como
            // uint16 da 65535 -> <=0 falso -> el semi-rage lockeaba cadaveres.
            int dead = mem.Read<int>(lockedPawn + offset::m_iHealth) <= 0;
            int sameTeam = mem.Read<int>(lockedPawn + offset::m_iTeamNum) == localTeam;
            if (dead || sameTeam) {
                if (stopKeysHeld) { AutoStop_ReleaseAll(); stopKeysHeld = false; }
                lockedPawn = 0;
            }
        }

        // ── 7. Buscar objetivo más cercano al centro ────────────
        if (lockedPawn == 0) {
            float closestDist = FLT_MAX;
            for (int i = 1; i <= 64; i++) {
                // EntityList cachea la tabla de paginas (~12ms TTL): el
                // traversal manual costaba ~10 RPMs por enemigo por tick.
                uintptr_t ctrl = EntityList::GetEntity(mem, entityList, i);
                if (!ctrl)  continue;
                uintptr_t pawn = EntityList::GetPawnFromController(mem, entityList, ctrl);
                if (!pawn || pawn == localAddr) continue;
                if (mem.Read<int>(pawn + offset::m_iTeamNum) == localTeam) continue;
                if (mem.Read<int>(pawn + offset::m_iHealth) <= 0)          continue;

                uint64_t eGS = mem.Read<uint64_t>(pawn + offset::m_pGameSceneNode);
                uint64_t eBA = eGS ? mem.Read<uint64_t>(eGS + offset::m_modelState + 0x80) : 0;
                if (!eBA) continue;
                Vector3  eHead = mem.Read<Vector3>(eBA + bones::head * 32);
                Vector3  eScr = eHead.WTS(viewMatrix);
                if (!eScr.IsValid() || eScr.z < 0.01f) continue;

                float eDist = sqrtf(powf(eScr.x - screenCX, 2) + powf(eScr.y - screenCY, 2));
                if (eDist < closestDist && eDist < maxFOV) {
                    closestDist = eDist;
                    lockedPawn = pawn;
                }
            }

            if (lockedPawn == 0) {
                if (stopKeysHeld) { AutoStop_ReleaseAll(); stopKeysHeld = false; }
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }
        }

        // ── 8. AIMBOT CONSTANTE ─────────────────────────────────
        uint64_t tGS = mem.Read<uint64_t>(lockedPawn + offset::m_pGameSceneNode);
        uint64_t tBA = tGS ? mem.Read<uint64_t>(tGS + offset::m_modelState + 0x80) : 0;
        // Sin bone array valido no hay cabeza que proyectar: apuntar a
        // (0,0,0) hacia el origen del mapa.
        Vector3 trackHead = {};
        if (tBA) {
            trackHead = GetPredictedHead(mem, lockedPawn, tBA, localAddr, semiWeaponId);
            AimAtWorldPos(mem, client, localAddr, trackHead, viewMatrix);
        }

        // ── 9. Verificar cruz sobre el objetivo ─────────────────
        int  crossIdx = mem.Read<int>(localAddr + offset::m_iIDEntIndex);
        bool onTarget = false;
        if (crossIdx >= 0) {
            uintptr_t cEnt = EntityList::GetEntity(mem, entityList, crossIdx);
            onTarget = (cEnt == lockedPawn);
        }

        // Auto-wall: m_iIDEntIndex nunca apunta al pawn a través de una
        // pared. Si la cabeza predicha está bajo la mira y el objetivo es
        // penetrable, cuenta como onTarget -> auto-stop y disparo funcionan
        // igual que con un objetivo visible. El chequeo de penetración se
        // cachea ~60ms: son varios traces por llamada y esto corre a 250Hz.
        // penOk va llaveado al pawn: un cambio de target no hereda el
        // resultado del anterior.
        static uintptr_t penPawn = 0;
        static auto      lastPenCheck = std::chrono::steady_clock::time_point();
        static bool      penOk = false;
        if (lockedPawn != penPawn) {
            penPawn = lockedPawn;
            penOk = false;
            lastPenCheck = std::chrono::steady_clock::time_point();
        }
        if (!onTarget && g_Settings.semiRage.autoWall && VisCheck_HasMap() && tBA) {
            const auto penNow = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::milliseconds>(penNow - lastPenCheck).count() >= 60) {
                penOk = IsTargetPenetrable(mem, localAddr, lockedPawn, semiWeaponId);
                lastPenCheck = penNow;
            }
            if (penOk) {
                Vector3 aimScr = trackHead.WTS(viewMatrix);
                if (aimScr.IsValid() && aimScr.z >= 0.01f) {
                    float adx = aimScr.x - screenCX;
                    float ady = aimScr.y - screenCY;
                    if (adx * adx + ady * ady < 25.0f)
                        onTarget = true;
                }
            }
        }

        // ── 10. Lógica de disparo + retorno ─────────────────────
        if (onTarget) {
            if (g_Settings.semiRage.autoStop) {
                if (!stopKeysHeld) {
                    AutoStop_Directional(mem, localAddr);
                    stopKeysHeld = true;
                }
                else {
                    AutoStop_Directional(mem, localAddr);
                }
            }

            Vector3 gVel = mem.Read<Vector3>(localAddr + offset::m_vecVelocity);
            float   gSpeed = sqrtf(gVel.x * gVel.x + gVel.y * gVel.y);

            if (gSpeed < FIRE_SPEED_THRESH) {
                // Última comprobación antes de disparar: visión directa o wallbang.
                if (!CanSemiRageFire(mem, localAddr, lockedPawn, semiWeaponId)) {
                    std::this_thread::sleep_for(std::chrono::microseconds(TRACK_TICK_US));
                    continue;
                }

                if (tBA) {
                    Vector3 finalHead = GetPredictedHead(mem, lockedPawn, tBA, localAddr, semiWeaponId);
                    AimAtWorldPos(mem, client, localAddr, finalHead, viewMatrix);
                }
                std::this_thread::sleep_for(std::chrono::microseconds(800));

                Vector3 preFireVel = mem.Read<Vector3>(localAddr + offset::m_vecVelocity);
                float   preFireSpeed = sqrtf(preFireVel.x * preFireVel.x + preFireVel.y * preFireVel.y);
                if (preFireSpeed >= FIRE_SPEED_THRESH) {
                    std::this_thread::sleep_for(std::chrono::microseconds(TRACK_TICK_US));
                    continue;
                }

                auto_fire();

                if (stopKeysHeld) {
                    AutoStop_ReleaseAll();
                    stopKeysHeld = false;
                }

                // Comportamiento diferente según el modo de peek
                if (peekEnabled && peekMarked) {
                    if (g_Settings.semiRage.peekMode == AutoPeekMode::Toggle) {
                        peekMarked = false;
                        g_Settings.semiRage.peekActiveState = false;
                        g_Settings.semiRage.peekJustFired = true;
                        Vector3 origin = peekOrigin;
                        peekOrigin = {};
                        std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        AutoPeek_ReturnToOrigin(mem, localAddr, origin);
                        lockedPawn = 0;
                    }
                    else { // Modo Hold
                        // No desmarcar, solo regresar al origen y seguir
                        std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        AutoPeek_ReturnToOrigin(mem, localAddr, peekOrigin);
                        // Mantenemos peekMarked = true y peekActiveState = true
                        // (la tecla sigue presionada, se volverá a activar en el próximo ciclo)
                        lockedPawn = 0;
                    }
                }
                else {
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                }
            }
        }
        else {
            if (stopKeysHeld) {
                AutoStop_ReleaseAll();
                stopKeysHeld = false;
            }
        }

        std::this_thread::sleep_for(std::chrono::microseconds(TRACK_TICK_US));
    }
}