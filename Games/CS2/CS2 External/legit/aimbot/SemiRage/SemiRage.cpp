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
#include "../../../cs/bone.hpp"

// ── Constantes ────────────────────────────────────────────────────
static constexpr float FIRE_SPEED_GATE = 12.0f;   // escalado original
static constexpr float FIRE_SPEED_THRESH = 1.0f;    // velocidad para disparar
static constexpr int   TRACK_TICK_US = 4000;
static constexpr float FRAME_DT = TRACK_TICK_US / 1'000'000.0f;
static constexpr float BULLET_SPEED = 800.0f;
static constexpr float PRED_DAMPING = 0.02f;   // predicción enemiga original
static constexpr float ENEMY_MOVING_THRESH = 40.0f;
static constexpr float AIM_DEADZONE_PX = 1.5f;
static constexpr float STOP_DIR_THRESH = 20.0f;   // umbral para freno direccional
static constexpr float MOUSE_YAW = 0.022f;        // m_yaw por defecto de CS2 (deg/count)
static constexpr float MOUSE_YAW_RAD = MOUSE_YAW * (3.14159265f / 180.0f);

// ── Sensibilidad ──────────────────────────────────────────────────
static float GetSemiRageSensitivity(Memory& mem, std::uintptr_t client)
{
    if (g_Settings.semiRage.autoSensitivity &&
        offset::dwSensitivity && offset::dwSensitivity_sensitivity)
    {
        uintptr_t sensPtr = mem.Read<uintptr_t>(client + offset::dwSensitivity);
        if (sensPtr)
        {
            float sens = mem.Read<float>(sensPtr + offset::dwSensitivity_sensitivity);
            if (sens > 0.0001f && std::isfinite(sens))
                return sens;
        }
    }
    float s = g_Settings.semiRage.sensitivity;
    return (s > 0.0001f && std::isfinite(s)) ? s : 1.0f;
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
                if (VisCheck_IsVisible(localEye, bonePos))
                    return true;
            }
        }
    }

    return VisCheck_IsVisible(localEye, targetOrigin + Vector3(0.0f, 0.0f, 64.0f)) ||
           VisCheck_IsVisible(localEye, targetOrigin + Vector3(0.0f, 0.0f, 40.0f));
}

static bool CanSemiRageFire(Memory& mem, uintptr_t localAddr, uintptr_t pawn)
{
    // Sin mapa no podemos saber si hay pared; confiamos en que la mira esta sobre el
    // objetivo (onTarget / m_iIDEntIndex), que es el sistema default.
    if (!VisCheck_HasMap())
        return true;

    // Con mapa: disparamos solo si es visible.
    return IsTargetVisible(mem, localAddr, pawn);
}

// ── Funciones de freno direccional ─────────────────────────────────
static void AutoStop_ReleaseAll()
{
    INPUT inp[4] = {};
    const WORD keys[4] = { 'W', 'A', 'S', 'D' };
    for (int i = 0; i < 4; i++) {
        inp[i].type = INPUT_KEYBOARD;
        inp[i].ki.wVk = keys[i];
        inp[i].ki.dwFlags = KEYEVENTF_KEYUP;
    }
    SendInput(4, inp, sizeof(INPUT));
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

    INPUT ip[4] = {};
    int num = 0;

    if (fwdSpeed > STOP_DIR_THRESH) {
        ip[num].type = INPUT_KEYBOARD; ip[num].ki.wVk = 'S'; num++;
    }
    else if (fwdSpeed < -STOP_DIR_THRESH) {
        ip[num].type = INPUT_KEYBOARD; ip[num].ki.wVk = 'W'; num++;
    }
    if (rightSpeed > STOP_DIR_THRESH) {
        ip[num].type = INPUT_KEYBOARD; ip[num].ki.wVk = 'A'; num++;
    }
    else if (rightSpeed < -STOP_DIR_THRESH) {
        ip[num].type = INPUT_KEYBOARD; ip[num].ki.wVk = 'D'; num++;
    }

    if (num > 0)
        SendInput(num, ip, sizeof(INPUT));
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
    float deadzone = std::max(AIM_DEADZONE_PX, sensitivity * 0.3f);
    if (sqrtf(dx * dx + dy * dy) < deadzone) return false;

    // Leer FOV para convertir píxeles a ángulos de forma precisa.
    float fov = 90.0f;
    if (offset::m_iFOV) {
        float fovRead = mem.Read<float>(localAddr + offset::m_iFOV);
        if (fovRead > 10.0f && fovRead < 150.0f) fov = fovRead;
    }

    const float halfWidth = g_Settings.screen.width * 0.5f;
    const float halfFovRad = (fov * 0.5f) * (3.14159265f / 180.0f);
    const float tanHalfFov = tanf(halfFovRad);

    // Ángulos exactos desde el centro de pantalla hasta el objetivo.
    float dYawRad = atan2f(dx * tanHalfFov, halfWidth);
    float dPitchRad = atan2f(dy * tanHalfFov, halfWidth);

    // Convertir ángulos a counts de mouse usando la sensibilidad.
    float countsX = dYawRad / (sensitivity * MOUSE_YAW_RAD);
    float countsY = dPitchRad / (sensitivity * MOUSE_YAW_RAD);

    // Limitar a la velocidad máxima configurada para evitar overshoot/shake.
    float maxAngleRad = g_Settings.semiRage.maxAimAnglePerTick * (3.14159265f / 180.0f);
    float maxCounts = maxAngleRad / (sensitivity * MOUSE_YAW_RAD);
    countsX = std::clamp(countsX, -maxCounts, maxCounts);
    countsY = std::clamp(countsY, -maxCounts, maxCounts);

    move_mouse({ countsX, countsY });
    return true;
}

// ── Predicción original ─────────────────────────────────────────────
static Vector3 GetPredictedHead(
    Memory& mem,
    uintptr_t lockedPawn,
    uint64_t  ba,
    uintptr_t localAddr,
    float     localSpeed)
{
    Vector3 headRaw = mem.Read<Vector3>(ba + bones::head * 32);
    Vector3 localVel = mem.Read<Vector3>(localAddr + offset::m_vecVelocity);
    Vector3 enemyVel = mem.Read<Vector3>(lockedPawn + offset::m_vecVelocity);
    Vector3 localPos = mem.Read<Vector3>(localAddr + offset::m_vOldOrigin);

    float localScale = localSpeed / FIRE_SPEED_GATE;
    if (localScale > 1.0f) localScale = 1.0f;

    float cx = headRaw.x - localVel.x * FRAME_DT * localScale * 10.0f;
    float cy = headRaw.y - localVel.y * FRAME_DT * localScale * 10.0f;
    float cz = headRaw.z - localVel.z * FRAME_DT * localScale * 10.0f;

    float enemySpeed = sqrtf(enemyVel.x * enemyVel.x +
        enemyVel.y * enemyVel.y +
        enemyVel.z * enemyVel.z);
    if (enemySpeed >= ENEMY_MOVING_THRESH) {
        float dx = headRaw.x - localPos.x;
        float dy = headRaw.y - localPos.y;
        float dz = headRaw.z - localPos.z;
        float dist = sqrtf(dx * dx + dy * dy + dz * dz);
        float dt = dist / BULLET_SPEED;

        cx += enemyVel.x * dt * PRED_DAMPING;
        cy += enemyVel.y * dt * PRED_DAMPING;
        cz += enemyVel.z * dt * PRED_DAMPING;
    }

    return Vector3(cx, cy, cz);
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
    uintptr_t lockedPawn = 0;
    bool      stopKeysHeld = false;

    bool    peekMarked = false;
    bool    peekKeyPrev = false;
    Vector3 peekOrigin = {};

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
            if (GetAsyncKeyState(g_Settings.semiRage.key) & 0x8000) {
                toggleState = !toggleState;
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
            }
            shouldActivate = toggleState;
            break;
        }

        if (!shouldActivate) {
            if (stopKeysHeld) { AutoStop_ReleaseAll(); stopKeysHeld = false; }
            lockedPawn = 0;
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
        Vector3       localVel = mem.Read<Vector3>(localAddr + offset::m_vecVelocity);
        float         localSpeed = sqrtf(localVel.x * localVel.x + localVel.y * localVel.y);

        float screenCX = g_Settings.screen.width * 0.5f;
        float screenCY = g_Settings.screen.height * 0.5f;
        float maxFOV = sqrtf(screenCX * screenCX + screenCY * screenCY);

        // ── 6. Validar locked pawn ──────────────────────────────
        // La mira siempre sigue al objetivo; solo filtramos por muerte o mismo equipo.
        if (lockedPawn != 0) {
            bool dead = mem.Read<uint16_t>(lockedPawn + offset::m_iHealth) <= 0;
            bool sameTeam = mem.Read<uint16_t>(lockedPawn + offset::m_iTeamNum) == (uint16_t)localTeam;
            if (dead || sameTeam) {
                if (stopKeysHeld) { AutoStop_ReleaseAll(); stopKeysHeld = false; }
                lockedPawn = 0;
            }
        }

        // ── 7. Buscar objetivo más cercano al centro ────────────
        if (lockedPawn == 0) {
            float closestDist = FLT_MAX;
            for (int i = 1; i <= 64; i++) {
                uintptr_t entry = mem.Read<uintptr_t>(entityList + (8 * (i & 0x7FFF) >> 9) + 16);
                if (!entry) continue;
                uintptr_t ctrl = mem.Read<uintptr_t>(entry + 0x70 * (i & 0x1FF));
                if (!ctrl)  continue;
                uintptr_t ph = mem.Read<uintptr_t>(ctrl + offset::m_hPlayerPawn);
                if (!ph)    continue;
                uintptr_t le = mem.Read<uintptr_t>(entityList + 0x8 * ((ph & 0x7FFF) >> 9) + 16);
                if (!le)    continue;
                uintptr_t pawn = mem.Read<uintptr_t>(le + 0x70 * (ph & 0x1FF));
                if (!pawn || pawn == localAddr) continue;
                if (mem.Read<uint16_t>(pawn + offset::m_iTeamNum) == (uint16_t)localTeam) continue;
                if (mem.Read<uint16_t>(pawn + offset::m_iHealth) <= 0)                   continue;

                uint64_t eGS = mem.Read<uint64_t>(pawn + offset::m_pGameSceneNode);
                uint64_t eBA = mem.Read<uint64_t>(eGS + offset::m_modelState + 0x80);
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
        uint64_t tBA = mem.Read<uint64_t>(tGS + offset::m_modelState + 0x80);
        Vector3 trackHead = GetPredictedHead(mem, lockedPawn, tBA, localAddr, localSpeed);
        AimAtWorldPos(mem, client, localAddr, trackHead, viewMatrix);

        // ── 9. Verificar cruz sobre el objetivo ─────────────────
        int  crossIdx = mem.Read<int>(localAddr + offset::m_iIDEntIndex);
        bool onTarget = false;
        if (crossIdx >= 0) {
            uintptr_t cLE = mem.Read<uintptr_t>(entityList + 0x8 * (crossIdx >> 9) + 0x10);
            uintptr_t cEnt = mem.Read<uintptr_t>(cLE + 0x70 * (crossIdx & 0x1FF));
            onTarget = (cEnt == lockedPawn);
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
                // Última comprobación antes de disparar: visión directa.
                if (!CanSemiRageFire(mem, localAddr, lockedPawn)) {
                    std::this_thread::sleep_for(std::chrono::microseconds(TRACK_TICK_US));
                    continue;
                }

                Vector3 finalHead = GetPredictedHead(mem, lockedPawn, tBA, localAddr, gSpeed);
                AimAtWorldPos(mem, client, localAddr, finalHead, viewMatrix);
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