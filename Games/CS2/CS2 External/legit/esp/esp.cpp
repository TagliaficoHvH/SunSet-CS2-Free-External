#include <Windows.h>
#include <unordered_set>
#include <unordered_map>
#include <chrono>
#include <algorithm>
#include "esp.h"
#include "../chams/chams.h"
#include "../vischeck/vischeck_manager.h"
#include "../aimbot/aimbot.h"
#include "../../cs/offsets/offsets.h"
#include "../../cs/entity_list.h"
#include "../../cs/game_globals.h"
#include "../../cs/game_utils.h"
#include <iostream>
#include <cfloat>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

// ==================== CONSTANTES ====================
namespace ESPConstants {
    constexpr float INDICATOR_SPACING = 15.0f;
    constexpr float INDICATOR_ICON_OFFSET_X = 8.0f;
    constexpr float INDICATOR_ICON_OFFSET_Y = 5.0f;
    constexpr int C4_CACHE_MS = 500;
    constexpr int MAX_HEALTH = 100;
    constexpr int ENTITY_SEARCH_START = 64;
    constexpr int ENTITY_SEARCH_END_PLAYERS = 65;
    constexpr int ENTITY_SEARCH_END_ITEMS = 1024;
    constexpr float C4_TEXT_SPACING = 15.0f;
    constexpr int C4_INFO_LINES = 4;
}

// ==================== ESTRUCTURAS ====================
struct PlayerInfo {
    int money = 0;
    bool hasHelmet = false;
    bool hasDefuseKit = false;
    bool dataValid = false;
};

struct IndicatorPosition {
    float x;
    float y;

    IndicatorPosition(float baseX, float baseY, float width, int offset, bool isIcon = false) {
        x = baseX - width / 2 - 35;
        y = baseY + (offset * ESPConstants::INDICATOR_SPACING);

        if (isIcon) {
            x += ESPConstants::INDICATOR_ICON_OFFSET_X;
            y += ESPConstants::INDICATOR_ICON_OFFSET_Y;
        }
    }
};

// Configuraci n de features
struct ESPFeatureConfig {
    bool enabled;
    int colorMode;
    float speed;
    RGBs color;

    ESPFeatureConfig() : enabled(false), colorMode(Static), speed(0.5f), color{ 1.0f, 1.0f, 1.0f } {}
};

// ==================== BONE CONNECTIONS (CORREGIDAS) ====================
BoneConnection boneConnections[] = {
    // Columna completa (sin saltear bone 3)
    BoneConnection(7, 6),   // head -> neck
    BoneConnection(6, 5),   // neck -> chest
    BoneConnection(5, 4),   // chest -> spine_mid
    BoneConnection(4, 3),   // spine_mid -> lower_spine
    BoneConnection(3, 2),   // lower_spine -> pelvis

    // Pelvis: spine_lower -> caderas
    BoneConnection(2, 17),
    BoneConnection(2, 20),

    // Brazo izquierdo
    BoneConnection(5, 9),
    BoneConnection(9, 10),
    BoneConnection(10, 11),

    // Brazo derecho
    BoneConnection(5, 13),
    BoneConnection(13, 14),
    BoneConnection(14, 15),

    // Pierna derecha
    BoneConnection(17, 18),
    BoneConnection(18, 19),

    // Pierna izquierda
    BoneConnection(20, 21),
    BoneConnection(21, 22),
};

// ==================== CACH  DE C4 ====================
struct C4Cache {
    uintptr_t entity = 0;
    uintptr_t ownerPawn = 0;
    std::chrono::steady_clock::time_point lastCheck;

    bool NeedsUpdate() const {
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - lastCheck).count();
        return elapsed >= ESPConstants::C4_CACHE_MS || entity == 0;
    }

    void Update(Memory& mem, uintptr_t client) {
        lastCheck = std::chrono::steady_clock::now();
        entity = 0;
        ownerPawn = 0;

        uintptr_t entity_list = GameGlobals::GetEntityList(mem, client);
        if (!entity_list) return;

        for (int i = ESPConstants::ENTITY_SEARCH_START; i < 512; i++) {
            uintptr_t ent = EntityList::GetEntity(mem, entity_list, i);
            if (!ent) continue;

            uint16_t itemDefIndex = mem.Read<uint16_t>(
                ent + offset::m_AttributeManager + offset::m_Item + offset::m_iItemDefinitionIndex
            );

            if (itemDefIndex == 49) { // C4
                entity = ent;

                uint32_t ownerHandle = mem.Read<uint32_t>(ent + offset::m_hOwnerEntity);
                if (ownerHandle != 0 && ownerHandle != 0xFFFFFFFF) {
                    ownerPawn = EntityList::GetEntityFromHandle(mem, entity_list, ownerHandle);
                }
                return;
            }
        }
    }

    bool PlayerHasC4(uintptr_t pCSPlayerPawn) const {
        return ownerPawn != 0 && ownerPawn == pCSPlayerPawn;
    }
} g_C4Cache;

// ==================== UTILIDADES ====================
inline bool IsInGame(Memory& mem, uintptr_t client) {
    return GameUtils::IsLocalPlayerOnATeam(mem, client);
}

PlayerInfo GetPlayerInfo(Memory& mem, uintptr_t player, uintptr_t pCSPlayerPawn) {
    PlayerInfo info;

    if (!g_Settings.esp.money && !g_Settings.esp.helmet && !g_Settings.esp.defuseKit) {
        return info;
    }

    if (g_Settings.esp.money) {
        uintptr_t moneyServices = mem.Read<uintptr_t>(player + offset::m_pInGameMoneyServices);
        if (moneyServices) {
            info.money = mem.Read<int>(moneyServices + offset::m_iAccount);
            if (info.money >= 0 && info.money <= 16000) {
                info.dataValid = true;
            }
        }
    }

    if (g_Settings.esp.helmet || g_Settings.esp.defuseKit) {
        uintptr_t itemServices = mem.Read<uintptr_t>(pCSPlayerPawn + offset::m_pItemServices);
        if (itemServices) {
            if (g_Settings.esp.helmet) {
                info.hasHelmet = mem.Read<bool>(itemServices + offset::m_bHasHelmet);
            }
            if (g_Settings.esp.defuseKit) {
                info.hasDefuseKit = mem.Read<bool>(itemServices + offset::m_bHasDefuser);
            }
        }
    }

    return info;
}


const char* GetWeaponName(uint64_t csPlayerPawn, Memory& mem, uintptr_t client) {
    static char weaponNameBuffer[64];
    weaponNameBuffer[0] = '\0';

    uintptr_t weaponServices = mem.Read<uintptr_t>(csPlayerPawn + offset::m_pWeaponServices);
    if (!weaponServices) {
        strcpy_s(weaponNameBuffer, "Unknown");
        return weaponNameBuffer;
    }

    uint32_t activeWeaponHandle = mem.Read<uint32_t>(weaponServices + offset::m_hActiveWeapon);
    if (!activeWeaponHandle || activeWeaponHandle == 0xFFFFFFFF) {
        strcpy_s(weaponNameBuffer, "Unknown");
        return weaponNameBuffer;
    }

    uintptr_t entity_list = GameGlobals::GetEntityList(mem, client);
    if (!entity_list) {
        strcpy_s(weaponNameBuffer, "Unknown");
        return weaponNameBuffer;
    }

    uintptr_t activeWeapon = EntityList::GetEntityFromHandle(mem, entity_list, activeWeaponHandle);
    if (!activeWeapon) {
        strcpy_s(weaponNameBuffer, "Unknown");
        return weaponNameBuffer;
    }

    uint16_t itemDefinitionIndex = mem.Read<uint16_t>(
        activeWeapon + offset::m_AttributeManager + offset::m_Item + offset::m_iItemDefinitionIndex
    );

    auto it = IndexToWeapon.find(itemDefinitionIndex);
    if (it != IndexToWeapon.end()) {
        strncpy_s(weaponNameBuffer, it->second.c_str(), sizeof(weaponNameBuffer) - 1);
        return weaponNameBuffer;
    }

    strcpy_s(weaponNameBuffer, "Unknown");
    return weaponNameBuffer;
}

// ==================== FUNCIONES DE DIBUJADO DE INDICADORES ====================
// Plantilla gen rica para indicadores (reduce c digo duplicado)
template<typename GetColorFunc, typename DrawFunc>
void DrawIndicator(float baseX, float baseY, float width, int& verticalOffset,
    bool enabled, GetColorFunc getColor, DrawFunc drawFunc) {
    if (!enabled) return;

    RGBs color = getColor();
    IndicatorPosition pos(baseX, baseY, width, verticalOffset, false);
    drawFunc(pos, color);
    verticalOffset++;
}

void DrawMoney(float baseX, float baseY, float width, int money, int& verticalOffset) {
    if (!g_Settings.esp.money || money < 0) return;

    char moneyText[32];
    snprintf(moneyText, sizeof(moneyText), "$%d", money);

    IndicatorPosition pos(baseX, baseY, width, verticalOffset, false);
    RGBs color = GetColorForMode(g_Settings.esp.colorModeMoney, g_Settings.esp.speedMoney, g_Settings.esp.moneyColor);

    Render::DrawTextA(pos.x, pos.y, moneyText, color);
    verticalOffset++;
}

void DrawC4Indicator(float baseX, float baseY, float width, int& verticalOffset) {
    if (!g_Settings.esp.c4Carrier) return;

    RGBs color = GetColorForMode(g_Settings.esp.colorModeC4Carrier, g_Settings.esp.speedC4Carrier, g_Settings.esp.c4CarrierColor);

    if (g_Settings.esp.useC4Icon) {
        IndicatorPosition pos(baseX, baseY, width, verticalOffset, true);
        ImGui::PushFont(WeaponIconFont);
        Render::DrawTextIcon(pos.x, pos.y, "o", color, g_Settings.esp.c4IconSize);
        ImGui::PopFont();
    }
    else {
        IndicatorPosition pos(baseX, baseY, width, verticalOffset, false);
        Render::DrawTextA(pos.x, pos.y, "[C4]", color);
    }

    verticalOffset++;
}

void DrawHelmet(float baseX, float baseY, float width, int& verticalOffset) {
    if (!g_Settings.esp.helmet) return;

    RGBs color = GetColorForMode(g_Settings.esp.colorModeHelmet, g_Settings.esp.speedHelmet, g_Settings.esp.helmetColor);

    if (g_Settings.esp.useHelmetIcon) {
        IndicatorPosition pos(baseX, baseY, width, verticalOffset, true);
        ImGui::PushFont(WeaponIconFont);
        Render::DrawTextIcon(pos.x, pos.y, "p", color, g_Settings.esp.helmetIconSize);
        ImGui::PopFont();
    }
    else {
        IndicatorPosition pos(baseX, baseY, width, verticalOffset, false);
        Render::DrawTextA(pos.x, pos.y, "[H]", color);
    }

    verticalOffset++;
}

void DrawDefuseKit(float baseX, float baseY, float width, int& verticalOffset) {
    if (!g_Settings.esp.defuseKit) return;

    RGBs color = GetColorForMode(g_Settings.esp.colorModeDefuseKit, g_Settings.esp.speedDefuseKit, g_Settings.esp.defuseKitColor);

    if (g_Settings.esp.useDefuseKitIcon) {
        IndicatorPosition pos(baseX, baseY, width, verticalOffset, true);
        ImGui::PushFont(WeaponIconFont);
        Render::DrawTextIcon(pos.x, pos.y, "r", color, g_Settings.esp.defuseKitIconSize);
        ImGui::PopFont();
    }
    else {
        IndicatorPosition pos(baseX, baseY, width, verticalOffset, false);
        Render::DrawTextA(pos.x, pos.y, "[KIT]", color);
    }

    verticalOffset++;
}

// ==================== FUNCIONES DE DIBUJADO PRINCIPALES ====================
void DrawPlayerBox(float x, float y, float width, float height, bool isVisible) {
    RGBs color;
    if (g_Settings.esp.visibleCheck && isVisible)
        color = GetColorForMode(g_Settings.esp.colorModeVisibleBox, g_Settings.esp.speedVisibleBox, g_Settings.esp.visibleBoxColor);
    else
        color = GetColorForMode(g_Settings.esp.colorModeBox, g_Settings.esp.speedBox, g_Settings.esp.boxColor);
    if (g_Settings.esp.espOutline) {
        Render::DrawRect(x - width / 2 - 1, y - 1, width + 2, height + 2, RGBs{ 0,0,0 }, 1);
    }
    Render::DrawRect(x - width / 2, y, width, height, color, 1);
}

void DrawPlayerName(float x, float y, const char* name) {
    RGBs color = GetColorForMode(g_Settings.esp.colorModeNameEsp, g_Settings.esp.speedNameEsp, g_Settings.esp.nameColor);
    ImVec2 textSize = ImGui::CalcTextSize(name);
    float nameX = x - (textSize.x / 2.0f);
    float nameY = y - 15;
    Render::DrawTextA(nameX, nameY, name, color);
}

void DrawPlayerWeapon(float x, float y, float height, uintptr_t pCSPlayerPawn, Memory& mem, uintptr_t client) {
    float weaponX = x;
    float weaponY = y + height + 5;
    RGBs color = GetColorForMode(g_Settings.esp.colorModeWeaponEsp, g_Settings.esp.speedWeaponEsp, g_Settings.esp.weaponColor);
    const char* weaponNameFallback = GetWeaponName(pCSPlayerPawn, mem, client);
    std::string weaponNameStr(weaponNameFallback);

    const char* weaponIcon = GetWeaponIcon(weaponNameStr);
    bool hasValidIcon = (weaponIcon != nullptr && strlen(weaponIcon) > 0);

    std::string displayName = weaponNameStr;
    if (!displayName.empty() && displayName != "Unknown") {
        displayName[0] = std::toupper(displayName[0]);
        std::replace(displayName.begin(), displayName.end(), '_', ' ');
    }

    if (g_Settings.esp.useWeaponIcons && hasValidIcon) {
        ImGui::PushFont(WeaponIconFont);
        Render::DrawTextIcon(weaponX, weaponY, weaponIcon, color, g_Settings.esp.weaponIconSize);
        ImGui::PopFont();
    }
    else {
        ImVec2 textSize = ImGui::CalcTextSize(displayName.c_str());
        float centeredX = x - (textSize.x / 2.0f);
        Render::DrawTextA(centeredX, weaponY, displayName.c_str(), color);
    }
}

void DrawPlayerHealth(float x, float y, float width, float height, int health) {
    float healthBarHeight = (float)health / ESPConstants::MAX_HEALTH * height;
    float healthBarX = x + width / 2 + 5;

    RGBs color;
    if (g_Settings.esp.healthBarColorByHp) {
        float hpPct = (float)health / ESPConstants::MAX_HEALTH;
        color.r = 1.0f - hpPct;
        color.g = hpPct;
        color.b = 0.0f;
    }
    else {
        color = GetColorForMode(g_Settings.esp.colorModeHealth, g_Settings.esp.speedHealth, g_Settings.esp.healthColor);
    }

    // Background
    Render::Line(healthBarX, y + height, healthBarX, y, RGBs{ 102 / 255.0f, 102 / 255.0f, 102 / 255.0f }, 2.0f);
    // Health bar
    Render::Line(healthBarX, y + height, healthBarX, y + height - healthBarHeight, color, 2.0f);
}

void DrawPlayerHealthText(float x, float y, float width, float height, int health) {
    char healthText[16];
    snprintf(healthText, sizeof(healthText), "%d", health);

    float healthBarHeight = (float)health / ESPConstants::MAX_HEALTH * height;
    float healthBarX = x + width / 2 + 5;

    ImVec2 textSize = ImGui::CalcTextSize(healthText);
    float textX = healthBarX + 6;                     // slightly right of the bar line
    float textY = (y + height - healthBarHeight) - textSize.y / 2.0f; // centered on the top of the green bar

    RGBs color = GetColorForMode(g_Settings.esp.colorModeHealTextEsp, g_Settings.esp.speedHealTextEsp, g_Settings.esp.healTextColor);
    Render::DrawTextA(textX, textY, healthText, color);
}

void DrawPlayerSkeleton(Memory& mem, uintptr_t bonearray, const view_matrix_t& view_matrix, float headX, float headY, float headheight, bool dimmed = false) {
    RGBs color = GetColorForMode(g_Settings.esp.colorModeSkeleton, g_Settings.esp.speedSkeleton, g_Settings.esp.skeletonColor);
    if (dimmed) { // penetrable-but-occluded target: fade the skeleton back
        color.r *= 0.45f;
        color.g *= 0.45f;
        color.b *= 0.45f;
    }
    float thickness = g_Settings.esp.skeletonLineThickness;

    float radius = headheight * 0.5f;
    if (radius < 2.0f) radius = 2.0f; // Prevent too small or negative radius

    if (g_Settings.esp.espOutline) {
        Render::Circle(headX, headY, radius, RGBs{ 0,0,0 }, thickness + 1.0f);
    }
    Render::Circle(headX, headY, radius, color, thickness);

    for (const auto& connection : boneConnections) {
        Vector3 VectorBone1 = mem.Read<Vector3>(bonearray + connection.bone1 * 32);
        Vector3 VectorBone2 = mem.Read<Vector3>(bonearray + connection.bone2 * 32);

        if (VectorBone1.x == 0.f && VectorBone1.y == 0.f && VectorBone1.z == 0.f) continue;
        if (VectorBone2.x == 0.f && VectorBone2.y == 0.f && VectorBone2.z == 0.f) continue;
        if (!VectorBone1.IsValid() || !VectorBone2.IsValid()) continue;

        Vector3 b1 = VectorBone1.WTS(view_matrix);
        Vector3 b2 = VectorBone2.WTS(view_matrix);
        if (b1.z < 0.01f || b2.z < 0.01f) continue;

        if (g_Settings.esp.espOutline) {
            Render::Line(b1.x, b1.y, b2.x, b2.y, RGBs{ 0,0,0 }, thickness + 1.2f);
        }
        Render::Line(b1.x, b1.y, b2.x, b2.y, color, thickness);
    }
}

void DrawPlayerDistance(float baseX, float baseY, float width, float distance, int& verticalOffset) {
    if (!g_Settings.esp.distanceEsp) return;

    char distText[32];
    snprintf(distText, sizeof(distText), "%.0fM", distance);

    RGBs color = GetColorForMode(
        g_Settings.esp.colorModeDistanceEsp,
        g_Settings.esp.speedDistanceEsp,
        g_Settings.esp.distanceColor
    );

    IndicatorPosition pos(baseX, baseY, width, verticalOffset, false);
    Render::DrawTextA(pos.x, pos.y, distText, color);
    verticalOffset++;
}

void DrawWallbangDamage(float baseX, float baseY, float width, int& verticalOffset,
                        uint16_t weaponId, const vischeck::VisPenetrationInfo& info) {
    char text[32];
    snprintf(text, sizeof(text), "~%d", static_cast<int>(VisCheck_EstimateDamage(weaponId, info) + 0.5f));
    RGBs color = GetColorForMode(g_Settings.esp.colorModeWallbang, g_Settings.esp.speedWallbang, g_Settings.esp.wallbangColor);
    IndicatorPosition pos(baseX, baseY, width, verticalOffset, false);
    Render::DrawTextA(pos.x, pos.y, text, color);
    verticalOffset++;
}

// ==================== PENETRATION INDICATOR (crosshair) ====================
static Vector3 AngleToDirection(const Vector3& angles)
{
    const float pitch = angles.x * (3.14159265f / 180.0f);
    const float yaw = angles.y * (3.14159265f / 180.0f);
    const float cosPitch = std::cos(pitch);
    return Vector3(std::cos(yaw) * cosPitch, std::sin(yaw) * cosPitch, -std::sin(pitch));
}

// Recorded during the player loop: best wallbangable enemy whose hitbox sits
// under the crosshair. Read by DrawPenetrationIndicator (enemy-check mode).
static struct { bool valid = false; float damage = 0.0f; } g_penEnemyHit;

// Aimware-style circle at screen center: traces the penetration ray along the
// current view direction and colors the ring by outcome — wallbangable
// (penetrable geo only), blocked (solid geo) or clear (open path).
// Default mode requires a confirmed damaging hit on an enemy (g_penEnemyHit);
// "Show all penetrable walls" falls back to pure surface detection.
void DrawPenetrationIndicator(const Vector3& localOrigin, const Vector3& viewAngles,
                              uint16_t weaponId)
{
    if (!g_Settings.esp.penIndicator || !VisCheck_HasMap()) return;

    const Vector3 eye = localOrigin + Vector3(0.0f, 0.0f, 64.0f);
    const Vector3 dir = AngleToDirection(viewAngles);
    const Vector3 end = eye + dir * g_Settings.esp.penIndicatorRange;

    vischeck::VisPenetrationInfo pinfo;
    VisCheck_CanPenetrate(eye, end, &pinfo);

    const bool ignoreEnemy = g_Settings.esp.penIndicatorIgnoreEnemy;
    bool wallbang = false;
    float hitDamage = 0.0f;
    if (ignoreEnemy) {
        wallbang = pinfo.penetrations > 0;
        if (wallbang && g_Settings.esp.penIndicatorDamage)
            hitDamage = VisCheck_EstimateDamage(weaponId, pinfo);
    } else {
        wallbang = g_penEnemyHit.valid;
        hitDamage = g_penEnemyHit.damage;
    }

    const float cx = g_Settings.screen.width * 0.5f;
    const float cy = g_Settings.screen.height * 0.5f;
    const float radius = g_Settings.esp.penIndicatorRadius;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    // penetrations > 0 = el rayo cruzó geo penetrable antes de cualquier
    // superficie sólida -> wallbang posible (aunque `reachable` sea false
    // porque más allá haya una pared sólida: el enemigo puede estar antes).
    // blockingMesh >= 0 = la primera superficie que detiene la bala es
    // sólida. En mapas sin máscara penetrable (inferno/nuke) CanPenetrate
    // devuelve todo a cero -> gris neutro, no rojo.
    const bool blocked = !wallbang && pinfo.blockingMesh >= 0;
    const RGBs col = wallbang ? g_Settings.esp.penWallbangColor
                    : blocked ? g_Settings.esp.penBlockedColor
                    : RGBs{ 0.55f, 0.55f, 0.55f };
    const ImU32 icol = Color(col);

    dl->AddCircle(ImVec2(cx, cy), radius, icol, 0, 1.5f);
    dl->AddCircleFilled(ImVec2(cx, cy), 1.5f, icol);

    if (wallbang && g_Settings.esp.penIndicatorDamage && hitDamage > 0.0f) {
        char text[32];
        snprintf(text, sizeof(text), "~%d", static_cast<int>(hitDamage + 0.5f));
        ImVec2 ts = ImGui::CalcTextSize(text);
        Render::DrawTextA(cx - ts.x * 0.5f, cy + radius + 3.0f, text, col);
    }
}

static uintptr_t ResolveEntityHandle(Memory& mem, uintptr_t entityList, uint32_t handle) {
    return EntityList::GetEntityFromHandle(mem, entityList, handle);
}

// ==================== PLAYER FLAGS (LEFT SIDE) ====================
void DrawPlayerFlags(Memory& mem, uintptr_t pCSPlayerPawn, uintptr_t entityList, float baseX, float baseY, float width) {
    if (!g_Settings.esp.playerFlags) return;

    RGBs color = GetColorForMode(g_Settings.esp.colorModePlayerFlags, g_Settings.esp.speedPlayerFlags, g_Settings.esp.playerFlagsColor);

    constexpr int FL_DUCKING = 1 << 2;
    int flags = mem.Read<int>(pCSPlayerPawn + offset::m_fFlags);
    bool isScoped = mem.Read<bool>(pCSPlayerPawn + offset::m_bIsScoped);
    float flashTime = mem.Read<float>(pCSPlayerPawn + offset::m_flFlashBangTime);

    bool isFlashed = (flashTime > 0.0f);
    bool isDucking = (flags & FL_DUCKING) != 0;

    bool isReloading = false;
    bool isPlanting = false;
    if ((g_Settings.esp.flagReloading || g_Settings.esp.flagPlanting) && entityList) {
        uintptr_t weaponServices = mem.Read<uintptr_t>(pCSPlayerPawn + offset::m_pWeaponServices);
        if (weaponServices) {
            uint32_t wepHandle = mem.Read<uint32_t>(weaponServices + offset::m_hActiveWeapon);
            uintptr_t weapon = ResolveEntityHandle(mem, entityList, wepHandle);
            if (weapon) {
                if (g_Settings.esp.flagReloading && offset::m_bInReload)
                    isReloading = mem.Read<bool>(weapon + offset::m_bInReload);
                // m_bStartedArming only exists on the C4 weapon entity; on any
                // other weapon that offset reads garbage (showed PLANT on CTs).
                if (g_Settings.esp.flagPlanting && offset::m_bStartedArming &&
                    offset::m_AttributeManager && offset::m_Item && offset::m_iItemDefinitionIndex) {
                    uint16_t itemIdx = mem.Read<uint16_t>(
                        weapon + offset::m_AttributeManager + offset::m_Item + offset::m_iItemDefinitionIndex);
                    if (itemIdx == 49)
                        isPlanting = mem.Read<bool>(weapon + offset::m_bStartedArming);
                }
            }
        }
    }

    bool isDefusing = false;
    if (g_Settings.esp.flagDefusing && offset::m_bIsDefusing)
        isDefusing = mem.Read<bool>(pCSPlayerPawn + offset::m_bIsDefusing);

    float leftX = baseX - width / 2.0f - 4.0f;
    float flagY = baseY;
    float fontSize = g_Settings.esp.playerFlagsFontSize;

    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImFont* font = ImGui::GetFont();
    if (!dl || !font) return;

    ImU32 col = IM_COL32(
        static_cast<int>(color.r * 255),
        static_cast<int>(color.g * 255),
        static_cast<int>(color.b * 255),
        255
    );

    auto drawFlag = [&](const char* text, bool condition) {
        if (!condition) return;
        ImVec2 sz = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, text);
        float x = leftX - sz.x;
        dl->AddText(font, fontSize, ImVec2(x + 1.0f, flagY + 1.0f), IM_COL32(0, 0, 0, 180), text);
        dl->AddText(font, fontSize, ImVec2(x, flagY), col, text);
        flagY += fontSize + 2.0f;
    };

    if (g_Settings.esp.flagScoped)     drawFlag("SCO", isScoped);
    if (g_Settings.esp.flagFlashed)    drawFlag("FL", isFlashed);
    if (g_Settings.esp.flagDucking)    drawFlag("DUCK", isDucking);
    if (g_Settings.esp.flagReloading)  drawFlag("R", isReloading);
    if (g_Settings.esp.flagDefusing)   drawFlag("DEF", isDefusing);
    if (g_Settings.esp.flagPlanting)   drawFlag("PLANT", isPlanting);
}

struct SoundRing {
    Vector3 worldPos;
    double spawnTime;
};
static std::vector<SoundRing> g_soundRings;

static void DrawGroundRingAt(const Vector3& center, float groundRadius, int alpha,
                             float thickness, const view_matrix_t& view_matrix,
                             const RGBs& color, ImDrawList* dl) {
    constexpr int SEGS = 32;
    ImVec2 screenPts[SEGS];
    bool allValid = true;

    for (int j = 0; j < SEGS; ++j) {
        float angle = (float)j / SEGS * 2.0f * 3.14159265f;
        Vector3 worldPt;
        worldPt.x = center.x + std::cos(angle) * groundRadius;
        worldPt.y = center.y + std::sin(angle) * groundRadius;
        worldPt.z = center.z;

        Vector3 s = worldPt.WTS(view_matrix);
        if (s.z < 0.01f) { allValid = false; break; }
        screenPts[j] = ImVec2(s.x, s.y);
    }
    if (!allValid) return;

    ImU32 ringCol = IM_COL32(static_cast<int>(color.r * 255),
                                static_cast<int>(color.g * 255),
                                static_cast<int>(color.b * 255), alpha);
    for (int j = 0; j < SEGS; ++j) {
        dl->AddLine(screenPts[j], screenPts[(j + 1) % SEGS], ringCol, thickness);
    }
}

static void DrawSoundRings(const Vector3& localOrigin, const view_matrix_t& view_matrix) {
    if (!g_Settings.esp.soundEsp) { g_soundRings.clear(); return; }

    double now = ImGui::GetTime();
    float maxGroundRadius = g_Settings.esp.soundEspRadius * 2.0f;
    float duration = g_Settings.esp.soundEspDuration / g_Settings.esp.soundEspSpeed;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    // Color dinámico según el modo y velocidad configurados
    RGBs color = GetColorForMode(
        g_Settings.esp.colorModeSoundEsp,
        g_Settings.esp.speedSoundEsp,
        g_Settings.esp.soundEspColor   // color base (se usa en Static y Pulse)
    );

    // Render and cull expired rings
    for (auto it = g_soundRings.begin(); it != g_soundRings.end();) {
        double age = now - it->spawnTime;
        if (age >= duration) {
            it = g_soundRings.erase(it);
            continue;
        }

        float pct = static_cast<float>(age / duration);
        float radius = pct * maxGroundRadius;
        int alpha = static_cast<int>((1.0f - pct) * 220);
        if (alpha >= 10) {
            DrawGroundRingAt(it->worldPos, radius, alpha, 2.5f, view_matrix, color, dl);
        }
        ++it;
    }
}

// Called per-player to spawn rings on footstep / landing
static void TrySpawnSoundRing(Memory& mem, uintptr_t pCSPlayerPawn, uintptr_t bonearray,
                              const Vector3& origin, const Vector3& velocity,
                              const Vector3& localOrigin) {
    if (!g_Settings.esp.soundEsp) return;

    float dist = origin.DistTo(localOrigin) / 39.37f;
    if (dist > g_Settings.esp.soundEspMaxDist) return;

    constexpr int FL_ONGROUND = 1 << 0;
    int flags = mem.Read<int>(pCSPlayerPawn + offset::m_fFlags);
    bool onGround = (flags & FL_ONGROUND) != 0;

    float speedXY = std::sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
    float speedTotal = std::sqrt(velocity.x * velocity.x + velocity.y * velocity.y + velocity.z * velocity.z);

    // Per-player state tracking
    static std::unordered_map<uintptr_t, double> lastStep;
    static std::unordered_map<uintptr_t, bool> useLeftFoot;
    static std::unordered_map<uintptr_t, bool> wasOnGround;
    static std::unordered_map<uintptr_t, double> lastSeen;
    static std::unordered_map<uintptr_t, float> lastEmitSoundTimes;
    static std::unordered_map<uintptr_t, double> lastSpawnTimes;

    double now = ImGui::GetTime();

    // Cleanup stale entries every ~10 seconds
    static double lastCleanup = 0.0;
    if (now - lastCleanup > 10.0) {
        for (auto it = lastSeen.begin(); it != lastSeen.end();) {
            if (now - it->second > 30.0) {
                uintptr_t staleKey = it->first;
                lastStep.erase(staleKey);
                useLeftFoot.erase(staleKey);
                wasOnGround.erase(staleKey);
                lastEmitSoundTimes.erase(staleKey);
                lastSpawnTimes.erase(staleKey);
                it = lastSeen.erase(it);
            } else {
                ++it;
            }
        }
        lastCleanup = now;
    }

    lastSeen[pCSPlayerPawn] = now;

    // Check transition from air to ground
    bool prevOnGround = false;
    auto groundIt = wasOnGround.find(pCSPlayerPawn);
    if (groundIt != wasOnGround.end()) {
        prevOnGround = groundIt->second;
    }

    // === ENGINE-ACCURATE SOUND ESP (m_flEmitSoundTime) ===
    if (offset::m_flEmitSoundTime != 0) {
        float emitSoundTime = mem.Read<float>(pCSPlayerPawn + offset::m_flEmitSoundTime);

        // If valid emit sound time received from engine
        if (emitSoundTime > 0.0f) {
            auto itEmit = lastEmitSoundTimes.find(pCSPlayerPawn);
            if (itEmit == lastEmitSoundTimes.end() || itEmit->second == 0.0f) {
                // First observation of this player pawn: record baseline and don't fire
                lastEmitSoundTimes[pCSPlayerPawn] = emitSoundTime;
                lastSpawnTimes[pCSPlayerPawn] = now;
                wasOnGround[pCSPlayerPawn] = onGround;
                return;
            }

            if (emitSoundTime != itEmit->second) {
                // Engine emitted a new sound for this player!
                itEmit->second = emitSoundTime;

                // Validate movement/airborne condition:
                // Only spawn ring if player is moving above minimum speed or in air / landing
                bool isMoving = speedXY >= g_Settings.esp.soundEspMinSpeed;
                bool isAirborneOrLanding = !onGround || (!prevOnGround && onGround);

                if (isMoving || isAirborneOrLanding) {
                    constexpr double MIN_SPAWN_INTERVAL = 0.15;
                    if (now - lastSpawnTimes[pCSPlayerPawn] >= MIN_SPAWN_INTERVAL) {
                        lastSpawnTimes[pCSPlayerPawn] = now;

                        bool left = useLeftFoot[pCSPlayerPawn];
                        useLeftFoot[pCSPlayerPawn] = !left;

                        Vector3 ringPos = origin;
                        if (bonearray != 0) {
                            Vector3 foot = mem.Read<Vector3>(bonearray + (left ? bones::left_feet : bones::right_feet) * 32);
                            if (foot.IsValid() && (foot.x != 0.f || foot.y != 0.f || foot.z != 0.f)) {
                                ringPos = foot;
                            }
                        }
                        ringPos.z -= 2.0f;

                        g_soundRings.push_back({ ringPos, now });
                    }
                }
            }
            wasOnGround[pCSPlayerPawn] = onGround;
            return;
        }
    }

    // === FALLBACK: VELOCITY & GROUND-TRANSITION HEURISTIC ===
    if (!prevOnGround && onGround) {
        // Just landed - spawn ring if falling fast or moving
        if (speedTotal > 30.0f || velocity.z < -80.0f) {
            Vector3 foot = (bonearray != 0) ? mem.Read<Vector3>(bonearray + bones::left_feet * 32) : origin;
            foot.z -= 2.0f;
            g_soundRings.push_back({ foot, now });
            lastStep[pCSPlayerPawn] = now;
        }
    }
    wasOnGround[pCSPlayerPawn] = onGround;

    if (!onGround) return;

    if (speedXY < g_Settings.esp.soundEspMinSpeed) return;

    // CS2 footstep intervals: walking ~0.55s, running ~0.30s
    float runFactor = std::clamp((speedXY - g_Settings.esp.soundEspMinSpeed) / 200.0f, 0.0f, 1.0f);
    float stepInterval = 0.55f - runFactor * 0.25f;

    auto it = lastStep.find(pCSPlayerPawn);
    if (it != lastStep.end() && (now - it->second) < stepInterval) return;

    // Alternate left / right foot position
    bool left = useLeftFoot[pCSPlayerPawn];
    useLeftFoot[pCSPlayerPawn] = !left;

    Vector3 foot = (bonearray != 0) ? mem.Read<Vector3>(bonearray + (left ? bones::left_feet : bones::right_feet) * 32) : origin;
    foot.z -= 2.0f;

    g_soundRings.push_back({ foot, now });
    lastStep[pCSPlayerPawn] = now;
}

void DrawChineseHat(const Vector3& headWorld, const view_matrix_t& view_matrix, const RGBs& color) {
    Vector3 tipWorld(headWorld.x, headWorld.y, headWorld.z + 7.5f);
    Vector3 tipScreen = tipWorld.WTS(view_matrix);
    if (tipScreen.z < 0.01f) return;

    constexpr int SEGS = 24;
    constexpr float RADIUS = 11.0f;
    constexpr float BRIM_Z_OFFSET = 0.5f;

    Vector3 brimScreen[SEGS];
    for (int i = 0; i < SEGS; i++) {
        float angle = (float)i / (float)SEGS * 6.2831853f;
        Vector3 brimWorld(
            headWorld.x + cosf(angle) * RADIUS,
            headWorld.y + sinf(angle) * RADIUS,
            headWorld.z + BRIM_Z_OFFSET
        );
        brimScreen[i] = brimWorld.WTS(view_matrix);
        if (brimScreen[i].z < 0.01f) return;
    }

    auto drawLine = [&](float x1, float y1, float x2, float y2, float thickness) {
        if (g_Settings.esp.espOutline)
            Render::Line(x1, y1, x2, y2, RGBs{ 0,0,0 }, thickness + 0.5f);
        Render::Line(x1, y1, x2, y2, color, thickness);
    };

    for (int i = 0; i < SEGS; i++)
        drawLine(
            brimScreen[i].x, brimScreen[i].y,
            brimScreen[(i + 1) % SEGS].x, brimScreen[(i + 1) % SEGS].y,
            1.0f
        );

    for (int i = 0; i < SEGS; i++)
        drawLine(
            brimScreen[i].x, brimScreen[i].y,
            tipScreen.x, tipScreen.y,
            0.8f
        );
}

// ==================== OUT OF FOV ARROWS WITH OVERLAP PREVENTION ====================
struct OutOfFovArrowTarget {
    Vector3 enemyPos;
    float distance;
    int health;
    RGBs color;
    float screenAngle;      // angle + PI / 2.0f
    float adjustedAngle;    // angle after relaxation
    float radius;           // distance from center
    int tier;               // concentric layer (0 = base outer ring, 1 = inner tier, etc.)
};

static std::vector<OutOfFovArrowTarget> g_outOfFovArrows;

static void ClearOutOfFovArrows() {
    g_outOfFovArrows.clear();
}

static void AddOutOfFovArrow(const Vector3& enemyPos, const Vector3& localPos,
    const Vector3& viewAngles, const view_matrix_t& viewMatrix,
    const RGBs& color, int health) {
    ImVec2 screenSize = ImGui::GetIO().DisplaySize;
    if (screenSize.x <= 1.0f || screenSize.y <= 1.0f) return;

    Vector3 screenPos = enemyPos.WTS(viewMatrix);

    // If target is in front of camera and inside screen bounds, it's on-screen (skip arrow)
    if (screenPos.z > 0.01f &&
        screenPos.x >= 0.0f && screenPos.x <= screenSize.x &&
        screenPos.y >= 0.0f && screenPos.y <= screenSize.y)
        return;

    float dx = enemyPos.x - localPos.x;
    float dy = enemyPos.y - localPos.y;

    float enemyYaw = atan2f(dy, dx);
    float cameraYaw = viewAngles.y * (M_PI / 180.f);
    float angle = enemyYaw - cameraYaw;

    while (angle > M_PI) angle -= 2.f * M_PI;
    while (angle < -M_PI) angle += 2.f * M_PI;

    float dist = enemyPos.DistTo(localPos) / 39.37f;
    float screenAngle = angle + M_PI / 2.f;

    // Normalize screenAngle to [0, 2*PI)
    while (screenAngle < 0.0f) screenAngle += 2.0f * M_PI;
    while (screenAngle >= 2.0f * M_PI) screenAngle -= 2.0f * M_PI;

    OutOfFovArrowTarget target;
    target.enemyPos = enemyPos;
    target.distance = dist;
    target.health = health;
    target.color = color;
    target.screenAngle = screenAngle;
    target.adjustedAngle = screenAngle;
    target.radius = g_Settings.esp.arrowDistance;
    target.tier = 0;

    g_outOfFovArrows.push_back(target);
}

void DrawOutOfFovArrow(const Vector3& enemyPos, const Vector3& localPos,
    const Vector3& viewAngles, const view_matrix_t& viewMatrix,
    const RGBs& color) {
    AddOutOfFovArrow(enemyPos, localPos, viewAngles, viewMatrix, color, 100);
}

static void DrawAllOutOfFovArrows() {
    if (g_outOfFovArrows.empty()) return;

    ImVec2 screenSize = ImGui::GetIO().DisplaySize;
    if (screenSize.x <= 1.0f || screenSize.y <= 1.0f) {
        g_outOfFovArrows.clear();
        return;
    }

    ImVec2 screenCenter(screenSize.x * 0.5f, screenSize.y * 0.5f);
    float baseRadius = g_Settings.esp.arrowDistance;
    float arrowSize = g_Settings.esp.arrowSize;
    float triH = arrowSize;
    float triB = arrowSize * 0.8f;
    const size_t count = g_outOfFovArrows.size();

    if (g_Settings.esp.arrowOverlapPrevention && count >= 2) {
        // 1. Sort targets by screenAngle counter-clockwise
        std::sort(g_outOfFovArrows.begin(), g_outOfFovArrows.end(),
            [](const OutOfFovArrowTarget& a, const OutOfFovArrowTarget& b) {
                return a.screenAngle < b.screenAngle;
            });

        // 2. Minimum angular clearance in radians between two adjacent arrows
        float minAngleClearance = (arrowSize * 1.65f) / (std::max)(baseRadius, 30.0f);
        constexpr float maxDeflection = 14.0f * (M_PI / 180.0f); // Max 14 degrees deflection

        // 3. Angular Relaxation Pass
        constexpr int ITERATIONS = 8;
        for (int iter = 0; iter < ITERATIONS; ++iter) {
            for (size_t i = 0; i < count; ++i) {
                size_t nextIdx = (i + 1) % count;
                float diff = g_outOfFovArrows[nextIdx].adjustedAngle - g_outOfFovArrows[i].adjustedAngle;

                // Wrap-around normalization
                while (diff < 0.0f) diff += 2.0f * M_PI;
                while (diff >= 2.0f * M_PI) diff -= 2.0f * M_PI;

                // Don't push across the major wrap-around gap (unless full circle cluster)
                if (nextIdx == 0 && diff > M_PI) continue;

                if (diff < minAngleClearance) {
                    float overlap = minAngleClearance - diff;
                    float push = overlap * 0.5f;

                    // Test deflection constraints
                    float def1 = (g_outOfFovArrows[i].adjustedAngle - push) - g_outOfFovArrows[i].screenAngle;
                    while (def1 > M_PI) def1 -= 2.0f * M_PI;
                    while (def1 < -M_PI) def1 += 2.0f * M_PI;

                    float def2 = (g_outOfFovArrows[nextIdx].adjustedAngle + push) - g_outOfFovArrows[nextIdx].screenAngle;
                    while (def2 > M_PI) def2 -= 2.0f * M_PI;
                    while (def2 < -M_PI) def2 += 2.0f * M_PI;

                    if (std::abs(def1) <= maxDeflection) {
                        g_outOfFovArrows[i].adjustedAngle -= push;
                    }
                    if (std::abs(def2) <= maxDeflection) {
                        g_outOfFovArrows[nextIdx].adjustedAngle += push;
                    }
                }
            }
        }

        // 4. Radial Tiering for remaining dense clusters
        // If arrows are still closer than 85% of minAngleClearance (e.g. 3+ enemies in a narrow hall),
        // stagger them into concentric radial tiers sorted by distance (closer enemies stay on outer ring).
        for (size_t i = 0; i < count; ++i) {
            for (size_t j = i + 1; j < count; ++j) {
                float diff = std::abs(g_outOfFovArrows[j].adjustedAngle - g_outOfFovArrows[i].adjustedAngle);
                while (diff > M_PI) diff = 2.0f * M_PI - diff;

                if (diff < minAngleClearance * 0.85f) {
                    // Close cluster detected: prioritize the closer enemy on the outer tier
                    if (g_outOfFovArrows[i].distance <= g_outOfFovArrows[j].distance) {
                        if (g_outOfFovArrows[j].tier <= g_outOfFovArrows[i].tier) {
                            g_outOfFovArrows[j].tier = g_outOfFovArrows[i].tier + 1;
                        }
                    } else {
                        if (g_outOfFovArrows[i].tier <= g_outOfFovArrows[j].tier) {
                            g_outOfFovArrows[i].tier = g_outOfFovArrows[j].tier + 1;
                        }
                    }
                }
            }
        }

        // Apply radial offsets based on tier
        const float tierStep = arrowSize * 1.35f;
        for (size_t i = 0; i < count; ++i) {
            if (g_outOfFovArrows[i].tier > 0) {
                g_outOfFovArrows[i].radius = (std::max)(baseRadius - g_outOfFovArrows[i].tier * tierStep, 25.0f);
            }
        }
    }

    // 5. Draw all arrows
    ImDrawList* draw = ImGui::GetBackgroundDrawList();

    for (const auto& target : g_outOfFovArrows) {
        float ang = target.adjustedAngle;
        float r = target.radius;

        float dirX = cosf(ang);
        float dirY = sinf(ang);

        float arrowX = screenCenter.x + dirX * r;
        float arrowY = screenCenter.y - dirY * r;

        float margin = triH + 6.0f;
        arrowX = std::clamp(arrowX, margin, screenSize.x - margin);
        arrowY = std::clamp(arrowY, margin, screenSize.y - margin);

        ImVec2 tip(arrowX + dirX * triH, arrowY - dirY * triH);
        ImVec2 left(arrowX + cosf(ang + 2.4f) * triB, arrowY - sinf(ang + 2.4f) * triB);
        ImVec2 right(arrowX + cosf(ang - 2.4f) * triB, arrowY - sinf(ang - 2.4f) * triB);

        ImU32 arrowColor = IM_COL32(
            static_cast<int>(target.color.r * 255),
            static_cast<int>(target.color.g * 255),
            static_cast<int>(target.color.b * 255),
            255
        );

        draw->AddTriangleFilled(tip, left, right, arrowColor);
        draw->AddTriangle(tip, left, right, IM_COL32(0, 0, 0, 255), 1.0f);
    }

    g_outOfFovArrows.clear();
}



// ==================== FUNCI N ESP PRINCIPAL (REFACTORIZADA Y CORREGIDA) ====================
void ProcessPlayer(Memory& mem, uintptr_t player, uintptr_t pCSPlayerPawn,
    const view_matrix_t& view_matrix, const Vector3& Localorigin,
    const Vector3& localViewAngles, uintptr_t entityList, int localControllerIndex,
    uint16_t weaponId) {
    // Verificar salud
    int health = EntityList::ReadHealth(mem, pCSPlayerPawn);
    if (health <= 0 || health > 100) return;

    // Leer nodos de escena y huesos
    uint64_t bonearray = EntityList::GetBoneArray(mem, pCSPlayerPawn);

    Vector3 origin = mem.Read<Vector3>(pCSPlayerPawn + offset::m_vOldOrigin);
    Vector3 head = mem.Read<Vector3>(bonearray + bones::head * 32);
    Vector3 velocity = mem.Read<Vector3>(pCSPlayerPawn + offset::m_vecVelocity);
    Vector3 viewAngles = mem.Read<Vector3>(pCSPlayerPawn + offset::m_angEyeAngles);

    // ========== VISIBLE CHECK (VisCheck BVH Raycast + Spotted Mask Fallback) ==========
    bool isVisible = false;
    if (g_Settings.esp.visibleCheck || g_Settings.chams.enabled) {
        if (VisCheck_HasMap()) {
            Vector3 localEye = Localorigin + Vector3(0.0f, 0.0f, 64.0f);
            if (head.IsValid() && head.DistTo(origin) < 150.0f) {
                isVisible = VisCheck_IsVisibleCached(localEye, head);
            }
            if (!isVisible) {
                isVisible = VisCheck_IsVisibleCached(localEye, origin + Vector3(0.0f, 0.0f, 45.0f));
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
            if (!isVisible && localControllerIndex < 0 && bSpotted) {
                isVisible = true;
            }
        }
    }

    // ========== AUTO-WALL: occluded but reachable through penetrable geo ==========
    // Gate = daño estimado > 0 via VisCheck_EstimateHitDamage (ray reaches the
    // enemy hitbox through penetrable surfaces only). penetrations > 0 inside
    // the API excludes clear line-of-sight so enemies that simply aren't
    // visible-checked don't get wallbang styling.
    const bool needPenCheck = g_Settings.esp.wallbangEsp ||
        (g_Settings.esp.penIndicator && !g_Settings.esp.penIndicatorIgnoreEnemy);
    bool isPenetrable = false;
    vischeck::VisPenetrationInfo penInfo;
    Vector3 chest = origin + Vector3(0.0f, 0.0f, 45.0f);
    if (!isVisible && needPenCheck && VisCheck_HasMap()) {
        Vector3 localEye = Localorigin + Vector3(0.0f, 0.0f, 64.0f);
        const float dmg = VisCheck_EstimateHitDamage(weaponId, localEye, chest, &penInfo);
        isPenetrable = dmg > 0.0f;

        // Penetration indicator (enemy-check mode): record the best wallbangable
        // enemy whose hitbox projects under the crosshair.
        if (isPenetrable && g_Settings.esp.penIndicator &&
            !g_Settings.esp.penIndicatorIgnoreEnemy) {
            Vector3 screenChest = chest.WTS(view_matrix);
            if (screenChest.z >= 0.01f) {
                const float dx = screenChest.x - g_Settings.screen.width * 0.5f;
                const float dy = screenChest.y - g_Settings.screen.height * 0.5f;
                const float hitRadius = g_Settings.esp.penIndicatorRadius + 12.0f;
                if (dx * dx + dy * dy <= hitRadius * hitRadius &&
                    (!g_penEnemyHit.valid || dmg > g_penEnemyHit.damage)) {
                    g_penEnemyHit.valid = true;
                    g_penEnemyHit.damage = dmg;
                }
            }
        }
    }

    // If ESP is disabled, we don't draw 2D overlays
    if (!g_Settings.esp.enabled) return;

    // Verificar C4
    bool hasC4 = g_Settings.esp.c4Carrier && g_C4Cache.PlayerHasC4(pCSPlayerPawn);

    // Sound ESP: spawn a ring on each footstep
    TrySpawnSoundRing(mem, pCSPlayerPawn, bonearray, origin, velocity, Localorigin);

    // Out of FOV Arrows
    if (g_Settings.esp.outOfFovArrows) {
        RGBs arrowColorToUse = GetColorForMode(g_Settings.esp.colorModeArrows, g_Settings.esp.speedArrows, g_Settings.esp.arrowColor);
        AddOutOfFovArrow(origin, Localorigin, localViewAngles, view_matrix, arrowColorToUse, health);
    }

    // World to Screen
    Vector3 screenPos = origin.WTS(view_matrix);
    Vector3 screenHead = head.WTS(view_matrix);

    if (screenHead.z < 0.01f) return;

    // ========== CORRECCI N DEL BOX ==========
    // Calcular el tama o de la cabeza
    float headheight = (screenPos.y - screenHead.y) / 8;

    // CORRECCI N: El hueso de la cabeza est  en el centro, necesitamos 
    // a adir espacio arriba para cubrir toda la cabeza
    // Ajusta este multiplicador (1.5f) si necesitas m s o menos espacio
    float headOffset = headheight * 1.5f;

    // Nueva posici n Y ajustada para la parte superior del box
    float adjustedHeadY = screenHead.y - headOffset;

    // Recalcular altura con la posici n ajustada
    float height = screenPos.y - adjustedHeadY;
    float width = height / 2.4f;

    // Calcular distancia
    float distance = origin.DistTo(Localorigin) / 39.37f; // convertir a metros aproximados

    // ========== RENDERIZADO ==========

    // 1. Indicadores (lado izquierdo) - Usar la posici n ajustada
    PlayerInfo playerInfo = GetPlayerInfo(mem, player, pCSPlayerPawn);
    int verticalOffset = 0;

    DrawMoney(screenHead.x, adjustedHeadY, width, playerInfo.money, verticalOffset);
    if (hasC4) DrawC4Indicator(screenHead.x, adjustedHeadY, width, verticalOffset);
    if (playerInfo.hasHelmet) DrawHelmet(screenHead.x, adjustedHeadY, width, verticalOffset);
    if (playerInfo.hasDefuseKit) DrawDefuseKit(screenHead.x, adjustedHeadY, width, verticalOffset);
    DrawPlayerDistance(screenHead.x, adjustedHeadY, width, distance, verticalOffset);
    if (isPenetrable && g_Settings.esp.wallbangDamage) {
        DrawWallbangDamage(screenHead.x, adjustedHeadY, width, verticalOffset, weaponId, penInfo);
    }

    // Player Flags (left side of box)
    DrawPlayerFlags(mem, pCSPlayerPawn, entityList, screenHead.x, adjustedHeadY, width);

    // 2. Box / 3D Box
    if (g_Settings.esp.box3D) {
        RGBs boxColor;
        if (g_Settings.esp.visibleCheck && isVisible)
            boxColor = GetColorForMode(g_Settings.esp.colorModeVisibleBox, g_Settings.esp.speedVisibleBox, g_Settings.esp.visibleBoxColor);
        else
            boxColor = GetColorForMode(g_Settings.esp.colorModeBox, g_Settings.esp.speedBox, g_Settings.esp.boxColor);
        Draw3DBox(origin, height, width, view_matrix, boxColor, g_Settings.esp.box3DThickness);
    }
    else if (g_Settings.esp.box) {
        DrawPlayerBox(screenHead.x, adjustedHeadY, width, height, isVisible);
    }

    // Wallbang indicator: small dot on the top-right corner of the box
    if (isPenetrable && g_Settings.esp.wallbangIcon) {
        RGBs iconColor = GetColorForMode(g_Settings.esp.colorModeWallbang, g_Settings.esp.speedWallbang, g_Settings.esp.wallbangColor);
        ImGui::GetBackgroundDrawList()->AddCircleFilled(
            ImVec2(screenHead.x + width / 2.0f, adjustedHeadY - 2.0f), 3.0f, Color(iconColor));
    }

    // 3. Nombre - Usar la posici n ajustada
    if (g_Settings.esp.nameEsp) {
        uintptr_t namePtr = mem.Read<uintptr_t>(player + offset::m_sSanitizedPlayerName);
        char playerName[128] = { 0 };

        if (namePtr) {
            mem.ReadArray(namePtr, playerName, sizeof(playerName));
            if (strlen(playerName) > 0) {
                DrawPlayerName(screenHead.x, adjustedHeadY, playerName);
            }
        }
    }

    // 4. Arma - Usar la posici n ajustada
    if (g_Settings.esp.weaponEsp) {
        DrawPlayerWeapon(screenHead.x, adjustedHeadY, height, pCSPlayerPawn, mem, client);
    }

    // 5. Texto de salud - Usar la posici n ajustada
    if (g_Settings.esp.healTextEsp) {
        DrawPlayerHealthText(screenHead.x, adjustedHeadY, width, height, health);
    }

    // 6. Barra de salud - Usar la posici n ajustada
    if (g_Settings.esp.health) {
        DrawPlayerHealth(screenHead.x, adjustedHeadY, width, height, health);
    }

    // 7. Skeleton (encima de todo)
    if (g_Settings.esp.skeleton) {
        DrawPlayerSkeleton(mem, bonearray, view_matrix, screenHead.x, screenHead.y, headheight,
            isPenetrable && g_Settings.esp.wallbangSkeleton);
    }

    // 8. Chinese Hat
    if (g_Settings.esp.chineseHat) {
        RGBs hatColor = GetColorForMode(g_Settings.esp.colorModeChineseHat, g_Settings.esp.speedChineseHat, g_Settings.esp.chineseHatColor);
        DrawChineseHat(head, view_matrix, hatColor);
    }

    // 9. Enemy FOV Indicator
    if (g_Settings.esp.enemyFovIndicator) {
        RGBs fovColor = GetColorForMode(g_Settings.esp.colorModeEnemyFov, g_Settings.esp.speedEnemyFov, g_Settings.esp.enemyFovColor);
        DrawEnemyFovIndicator(head, viewAngles, view_matrix, fovColor, g_Settings.esp.enemyFovLength, g_Settings.esp.enemyFovThickness);
    }

    // 10. Movement Prediction
    if (g_Settings.esp.movementPrediction) {
        RGBs predColor = GetColorForMode(g_Settings.esp.colorModeMovementPrediction, g_Settings.esp.speedMovementPrediction, g_Settings.esp.movementPredictionColor);
        DrawMovementPrediction(origin, velocity, view_matrix, predColor, g_Settings.esp.movementPredictionTime, g_Settings.esp.movementPredictionThickness);
    }

}

// ==================== PLANTED C4 ESP ====================
namespace {
    // Reads the defuser's name by matching the bomb-defuser pawn handle
    // against each controller's m_hPlayerPawn. Only called while defusing.
    std::string GetBombDefuserName(Memory& mem, uintptr_t client, uintptr_t defuserPawn)
    {
        uintptr_t entityList = GameGlobals::GetEntityList(mem, client);
        if (!entityList || !defuserPawn) return {};

        for (int i = 1; i <= 64; i++) {
            uintptr_t ctrl = EntityList::GetEntity(mem, entityList, i);
            if (!ctrl) continue;

            uintptr_t pawn = EntityList::GetPawnFromController(mem, entityList, ctrl);
            if (pawn != defuserPawn) continue;

            uintptr_t namePtr = mem.Read<uintptr_t>(ctrl + offset::m_sSanitizedPlayerName);
            if (!namePtr) return {};
            char name[128] = {};
            mem.ReadArray(namePtr, name, sizeof(name));
            return std::string(name);
        }
        return {};
    }
}

namespace {
    // dwPlantedC4 comes from a cs2-dumper signature that can fail after game
    // updates, leaving the offset at 0 (reads then return the client.dll
    // header bytes). Fallback: scan the entity list for an entity whose
    // C_PlantedC4 fields look right (valid scene node, blow time inside the
    // next 45s, bomb site 0/1).
    int s_c4EntityIndex = -1;
    auto s_c4LastScan = std::chrono::steady_clock::time_point{};

    bool LooksLikePlantedC4(Memory& mem, uintptr_t ent, float currentTime)
    {
        if (!mem.Read<uintptr_t>(ent + offset::m_pGameSceneNode)) return false;

        // NaN fails every comparison, so it would slip through the range
        // checks below — require a finite blow timestamp inside the window.
        float blow = mem.Read<float>(ent + offset::m_flC4Blow);
        if (!std::isfinite(blow)) return false;
        if (blow <= currentTime || blow > currentTime + 45.0f) return false;

        int32_t site = mem.Read<int32_t>(ent + offset::m_nBombSite);
        if (site < 0 || site > 1) return false;

        // Extra discriminators to reject random entities whose fields
        // happen to land in range.
        if (offset::m_bBeingDefused) {
            uint8_t defused = mem.Read<uint8_t>(ent + offset::m_bBeingDefused);
            if (defused > 1) return false;
        }
        if (offset::m_flDefuseLength) {
            float defLen = mem.Read<float>(ent + offset::m_flDefuseLength);
            if (!std::isfinite(defLen)) return false;
            if (defLen != 0.0f && (defLen < 3.0f || defLen > 15.0f)) return false;
        }
        return true;
    }

    uintptr_t ResolvePlantedC4(Memory& mem, uintptr_t client, float currentTime)
    {
        // Fast path: global pointer from the dumper.
        if (offset::dwPlantedC4) {
            uintptr_t p = mem.Read<uintptr_t>(client + offset::dwPlantedC4);
            if (p > 0x10000 && p < 0x00007FFFFFFFFFFF &&
                LooksLikePlantedC4(mem, p, currentTime))
                return p;
        }

        uintptr_t entity_list = GameGlobals::GetEntityList(mem, client);
        if (!entity_list) return 0;

        // Cached index: cheap re-validation every frame.
        if (s_c4EntityIndex >= 0) {
            uintptr_t ent = EntityList::GetEntity(mem, entity_list, s_c4EntityIndex);
            if (ent && LooksLikePlantedC4(mem, ent, currentTime))
                return ent;
            s_c4EntityIndex = -1;
        }

        // Full scan, throttled to ~1.3 Hz.
        auto now = std::chrono::steady_clock::now();
        if (now - s_c4LastScan < std::chrono::milliseconds(750)) return 0;
        s_c4LastScan = now;

        for (int i = ESPConstants::ENTITY_SEARCH_START; i < 2048; ++i) {
            uintptr_t ent = EntityList::GetEntity(mem, entity_list, i);
            if (!ent || !LooksLikePlantedC4(mem, ent, currentTime)) continue;
            s_c4EntityIndex = i;
            return ent;
        }
        return 0;
    }
}

void PlantedC4ESP(Memory& mem, uintptr_t client, const view_matrix_t& view_matrix, float currentTime) {
    if (!g_Settings.esp.plantedC4) return;

    uintptr_t planted_c4_ptr = ResolvePlantedC4(mem, client, currentTime);
    uintptr_t c4_node = planted_c4_ptr ? mem.Read<uintptr_t>(planted_c4_ptr + offset::m_pGameSceneNode) : 0;
    Vector3 c4_position{};
    if (c4_node) c4_position = mem.Read<Vector3>(c4_node + offset::m_vecAbsOrigin);
    float blowTime = planted_c4_ptr ? mem.Read<float>(planted_c4_ptr + offset::m_flC4Blow) : 0.0f;
    int32_t site = planted_c4_ptr ? mem.Read<int32_t>(planted_c4_ptr + offset::m_nBombSite) : -1;

    if (!planted_c4_ptr || !c4_node) return;
    if (!c4_position.IsValid()) return;

    Vector3 screenPos = c4_position.WTS(view_matrix);
    if (screenPos.z < 0.01f) return;

    bool isBeingDefused = offset::m_bBeingDefused
        ? mem.Read<bool>(planted_c4_ptr + offset::m_bBeingDefused) : false;
    float defuseCountdown = offset::m_flDefuseCountDown
        ? mem.Read<float>(planted_c4_ptr + offset::m_flDefuseCountDown) : 0.0f;
    float defuseLength = offset::m_flDefuseLength
        ? mem.Read<float>(planted_c4_ptr + offset::m_flDefuseLength) : 0.0f;

    // A planted bomb always has a blow timestamp ~40s in the future.
    // If it already went off (defused/expired entity lingering), bail out.
    if (blowTime <= 0.0f) return;

    // currentTime fallback: a freshly planted bomb has ~40s left.
    if (currentTime <= 0.0f)
        currentTime = blowTime - 40.0f;

    float timeUntilBoom = blowTime - currentTime;
    if (timeUntilBoom < -1.0f) return; // already exploded
    if (timeUntilBoom < 0.0f || timeUntilBoom > 45.0f)
        timeUntilBoom = 0.0f;

    // In CS2 m_flDefuseCountDown is the remaining defuse time in seconds
    // (counts down while m_bBeingDefused is set). Older dumps treated it as
    // an absolute timestamp; accept both interpretations.
    float timeUntilDefused = 0.0f;
    float defuseProgress = 0.0f;

    if (isBeingDefused) {
        if (defuseCountdown > 0.0f && defuseCountdown <= 15.0f) {
            // Remaining-time interpretation (current CS2 schema).
            timeUntilDefused = defuseCountdown;
            float length = (defuseLength > 0.0f && defuseLength <= 15.0f) ? defuseLength : 10.0f;
            defuseProgress = 1.0f - (defuseCountdown / length);
            if (defuseProgress < 0.0f) defuseProgress = 0.0f;
            if (defuseProgress > 1.0f) defuseProgress = 1.0f;
        }
        else {
            // Legacy timestamp interpretation fallback.
            float length = (defuseLength > 0.0f && defuseLength <= 15.0f) ? defuseLength : 10.0f;
            float elapsed;
            if (defuseCountdown > currentTime)
                elapsed = currentTime - (defuseCountdown - length);
            else
                elapsed = currentTime - (blowTime - length);

            timeUntilDefused = length - elapsed;
            if (timeUntilDefused < 0.0f) timeUntilDefused = 0.0f;
            if (timeUntilDefused > 15.0f) timeUntilDefused = 0.0f;

            defuseProgress = elapsed / length;
            if (defuseProgress > 1.0f) defuseProgress = 1.0f;
        }
    }

    // Colores
    RGBs indicatorColor = GetColorForMode(
        g_Settings.esp.colorModePlantedC4,
        g_Settings.esp.speedPlantedC4,
        g_Settings.esp.plantedC4Color
    );

    RGBs infoColor = GetColorForMode(
        g_Settings.esp.colorModePlantedC4Info,
        g_Settings.esp.speedPlantedC4Info,
        g_Settings.esp.plantedC4InfoColor
    );

    float currentY = screenPos.y;

    // 1. INDICADOR PRINCIPAL (Icono o Texto)
    if (g_Settings.esp.usePlantedC4Icon) {
        ImGui::PushFont(WeaponIconFont);
        Render::DrawTextIcon(screenPos.x, currentY, "o", indicatorColor, g_Settings.esp.plantedC4IconSize);
        ImGui::PopFont();
    }
    else {
        const char* c4Text = "C4 PLANTED";
        ImVec2 textSize = ImGui::CalcTextSize(c4Text);
        Render::DrawTextA(screenPos.x - (textSize.x / 2.0f), currentY, c4Text, indicatorColor);
    }

    currentY += ESPConstants::C4_TEXT_SPACING;

    // 2. SITIO (A o B)
    if (g_Settings.esp.plantedC4Info && g_Settings.esp.showPlantedC4Site) {
        const char* siteText = (site == 1) ? "Site: B" : "Site: A";
        ImVec2 textSize = ImGui::CalcTextSize(siteText);
        Render::DrawTextA(screenPos.x - (textSize.x / 2.0f), currentY, siteText, infoColor);
        currentY += ESPConstants::C4_TEXT_SPACING;
    }

    // 3. TIEMPO HASTA EXPLOSI N
    if (g_Settings.esp.plantedC4Info && g_Settings.esp.showPlantedC4Timer) {
        char timeText[32];
        snprintf(timeText, sizeof(timeText), "%.1fs", timeUntilBoom);

        // Cambiar color seg n urgencia
        RGBs timeColor = infoColor;
        if (timeUntilBoom <= 5.0f) {
            timeColor = { 1.0f, 0.0f, 0.0f }; // Rojo cr tico
        }
        else if (timeUntilBoom <= 10.0f) {
            timeColor = { 1.0f, 1.0f, 0.0f }; // Amarillo advertencia
        }

        ImVec2 textSize = ImGui::CalcTextSize(timeText);
        Render::DrawTextA(screenPos.x - (textSize.x / 2.0f), currentY, timeText, timeColor);
        currentY += ESPConstants::C4_TEXT_SPACING;
    }

    // 4. ESTADO DE DESACTIVACI N
    if (g_Settings.esp.plantedC4Info && g_Settings.esp.showPlantedC4DefuseStatus && isBeingDefused) {
        char defusingText[64];

        if (timeUntilDefused > 0.0f) {
            // Mostrar cuenta regresiva
            snprintf(defusingText, sizeof(defusingText), "DEFUSING: %.1fs", timeUntilDefused);
        }
        else {
            // Si no podemos calcular el tiempo, mostrar solo estado
            snprintf(defusingText, sizeof(defusingText), "DEFUSING...");
        }

        // Color seg n si hay tiempo suficiente
        RGBs defusingColor;
        if (timeUntilDefused > 0.0f && timeUntilDefused < timeUntilBoom) {
            defusingColor = { 0.0f, 1.0f, 0.0f }; // Verde - se puede desactivar
        }
        else if (timeUntilDefused > 0.0f) {
            defusingColor = { 1.0f, 0.0f, 0.0f }; // Rojo - no alcanza
        }
        else {
            defusingColor = { 1.0f, 1.0f, 0.0f }; // Amarillo - calculando
        }

        ImVec2 textSize = ImGui::CalcTextSize(defusingText);
        Render::DrawTextA(screenPos.x - (textSize.x / 2.0f), currentY, defusingText, defusingColor);
        currentY += ESPConstants::C4_TEXT_SPACING;

        // Show who is defusing, when the handle resolves to a pawn.
        if (offset::m_hBombDefuser && g_Settings.esp.plantedC4Info) {
            uint32_t defuserHandle = mem.Read<uint32_t>(planted_c4_ptr + offset::m_hBombDefuser);
            uintptr_t defuserPawn = EntityList::GetEntityFromHandle(mem,
                GameGlobals::GetEntityList(mem, client), defuserHandle);
            if (defuserPawn) {
                std::string defuserName = GetBombDefuserName(mem, client, defuserPawn);
                if (!defuserName.empty()) {
                    char defuserText[160];
                    snprintf(defuserText, sizeof(defuserText), "by %s", defuserName.c_str());
                    ImVec2 dnSize = ImGui::CalcTextSize(defuserText);
                    Render::DrawTextA(screenPos.x - (dnSize.x / 2.0f), currentY, defuserText, infoColor);
                    currentY += ESPConstants::C4_TEXT_SPACING;
                }
            }
        }
    }

    // 5. INDICADOR DE SI ES POSIBLE DESACTIVAR (cuando NO se est  desactivando)
    if (g_Settings.esp.plantedC4Info && g_Settings.esp.showPlantedC4DefuseTime && !isBeingDefused) {
        const float DEFUSE_TIME_WITH_KIT = 5.0f;
        const float DEFUSE_TIME_NO_KIT = 10.0f;

        char defuseStatusText[32];
        RGBs defuseStatusColor;

        if (timeUntilBoom > DEFUSE_TIME_NO_KIT) {
            // Hay tiempo suficiente incluso sin kit
            snprintf(defuseStatusText, sizeof(defuseStatusText), "Can Defuse");
            defuseStatusColor = { 0.0f, 1.0f, 0.0f }; // Verde
        }
        else if (timeUntilBoom > DEFUSE_TIME_WITH_KIT) {
            // Solo se puede con kit
            snprintf(defuseStatusText, sizeof(defuseStatusText), "Kit Needed");
            defuseStatusColor = { 1.0f, 1.0f, 0.0f }; // Amarillo
        }
        else {
            // Ya no hay tiempo
            snprintf(defuseStatusText, sizeof(defuseStatusText), "Too Late");
            defuseStatusColor = { 1.0f, 0.0f, 0.0f }; // Rojo
        }

        ImVec2 textSize = ImGui::CalcTextSize(defuseStatusText);
        Render::DrawTextA(screenPos.x - (textSize.x / 2.0f), currentY, defuseStatusText, defuseStatusColor);
    }
}

// ==================== FUNCI N ESP PRINCIPAL(ACTUALIZADA) ====================
void ESP(Memory& mem, uintptr_t client) {
    VisCheck_Update(mem, client);

    // Planted C4 and the penetrable-world overlay have their own toggles and
    // must work even with the master player ESP disabled. The penetration
    // indicator in enemy-check mode also needs the player loop.
    const bool needPenEnemy = g_Settings.esp.penIndicator && !g_Settings.esp.penIndicatorIgnoreEnemy;
    const bool playerEsp = g_Settings.esp.enabled || g_Settings.chams.enabled || needPenEnemy;
    const bool wantC4 = g_Settings.esp.plantedC4;
    const bool wantPenInd = g_Settings.esp.penIndicator;
    if ((!playerEsp && !wantC4 && !wantPenInd) || !IsInGame(mem, client)) return;
    g_penEnemyHit.valid = false;
    g_penEnemyHit.damage = 0.0f;

    // Leer datos del jugador local
    uintptr_t localPlayer = GameGlobals::GetLocalPawn(mem, client);
    if (!localPlayer) return;

    Vector3 localViewAngles = mem.Read<Vector3>(localPlayer + offset::m_angEyeAngles);
    Vector3 Localorigin = mem.Read<Vector3>(localPlayer + offset::m_vOldOrigin);
    view_matrix_t view_matrix = GameGlobals::GetViewMatrix(mem, client);
    int localTeam = mem.Read<int>(localPlayer + offset::m_iTeamNum);
    uintptr_t entity_list = GameGlobals::GetEntityList(mem, client);

    // USAR OFFSET +0x30 PARA CURRENT TIME
    uintptr_t globalVars = GameGlobals::GetGlobalVars(mem, client);
    float currentTime = 0.0f;
    if (globalVars) {
        currentTime = mem.Read<float>(globalVars + 0x30);
    }

    // Current weapon for the wallbang damage estimates (resolved once per frame)
    uint16_t espWeaponId = 0;
    if (g_Settings.esp.wallbangEsp || needPenEnemy ||
        (g_Settings.esp.penIndicator && g_Settings.esp.penIndicatorDamage)) {
        espWeaponId = GetCurrentWeaponIndex(mem, client, localPlayer);
    }

    // ========== LOCAL CONTROLLER INDEX for visible check ==========
    // Resolve the local player controller to get its slot index in the entity list.
    // This index is used as the bit position in m_entitySpottedState (bSpottedByMask).
    int localControllerIndex = -1;
    if ((g_Settings.esp.visibleCheck || g_Settings.chams.enabled) && entity_list) {
        localControllerIndex = EntityList::FindLocalController(mem, entity_list,
            GameGlobals::GetLocalController(mem, client)).index;
    }

    // Actualizar cach  de C4 del jugador (para indicador de portador)
    if (g_Settings.esp.c4Carrier && g_C4Cache.NeedsUpdate()) {
        g_C4Cache.Update(mem, client);
    }

    // Limpiar flechas fuera de pantalla para este frame
    ClearOutOfFovArrows();

    // Iterar sobre jugadores (solo si el ESP de jugadores esta activo)
    if (playerEsp) {
        for (int playerIndex = 1; playerIndex < ESPConstants::ENTITY_SEARCH_END_PLAYERS; ++playerIndex) {
            uintptr_t player = EntityList::GetEntity(mem, entity_list, playerIndex);
            if (!player) continue;

            // Verificar equipo
            int playerTeam = EntityList::ReadTeamNum(mem, player);
            if (playerTeam == localTeam) continue;

            // Obtener pawn del jugador
            uintptr_t pCSPlayerPawn = EntityList::GetPawnFromController(mem, entity_list, player);
            if (!pCSPlayerPawn || pCSPlayerPawn == localPlayer) continue;

            // Procesar jugador
            ProcessPlayer(mem, player, pCSPlayerPawn, view_matrix, Localorigin, localViewAngles, entity_list, localControllerIndex, espWeaponId);
        }

        // Out of FOV Arrows: renderizar con prevención de superposición
        if (g_Settings.esp.outOfFovArrows) {
            DrawAllOutOfFovArrows();
        }

        // Sound ESP: draw all active footstep rings
        DrawSoundRings(Localorigin, view_matrix);
    }

    // Indicador de penetración en la mira (auto-wall)
    if (wantPenInd) {
        DrawPenetrationIndicator(Localorigin, localViewAngles, espWeaponId);
    }

    // ESP de C4 plantada
    if (wantC4) {
        PlantedC4ESP(mem, client, view_matrix, currentTime);
    }
}

// ==================== DROPPED WEAPON ESP ====================
void DroppedWeaponESP(Memory& mem, uintptr_t client) {
    if (!g_Settings.esp.droppedWeapon || !IsInGame(mem, client)) return;

    // ~960 entity slots scanned per call: run at ~20Hz instead of every
    // frame — dropped weapons don't need 60fps updates to look right.
    static int s_frame = 0;
    if ((s_frame++ % 3) != 0) return;

    view_matrix_t view_matrix = GameGlobals::GetViewMatrix(mem, client);
    uintptr_t entity_list = GameGlobals::GetEntityList(mem, client);

    for (int i = ESPConstants::ENTITY_SEARCH_START; i < ESPConstants::ENTITY_SEARCH_END_ITEMS; i++) {
        uintptr_t itemEntity = EntityList::GetEntity(mem, entity_list, i);
        if (!itemEntity) continue;

        uintptr_t itemEntityNode = mem.Read<uintptr_t>(itemEntity + offset::m_pGameSceneNode);
        if (!itemEntityNode) continue;

        Vector3 itemEntityOrigin = mem.Read<Vector3>(itemEntityNode + offset::m_vecOrigin);

        // Verificar origen v lido
        if (itemEntityOrigin.x == 0.0f && itemEntityOrigin.y == 0.0f && itemEntityOrigin.z == 0.0f) {
            continue;
        }

        Vector3 screenPos = itemEntityOrigin.WTS(view_matrix);
        if (screenPos.z < 0.01f) continue;

        // Verificar que el item no tenga due o (est  realmente tirado)
        uint32_t ownerHandle = mem.Read<uint32_t>(itemEntity + offset::m_hOwnerEntity);
        if (ownerHandle != 0xFFFFFFFF) continue;

        // Leer  ndice del arma
        uint16_t itemDefinitionIndex = mem.Read<uint16_t>(
            itemEntity + offset::m_AttributeManager + offset::m_Item + offset::m_iItemDefinitionIndex
        );

        // Buscar en IndexToWeapon
        auto it = IndexToWeapon.find(itemDefinitionIndex);
        if (it == IndexToWeapon.end()) continue;

        std::string weaponName = it->second;

        // Filtrar elementos no deseados
        if (weaponName.find("glove") != std::string::npos ||
            weaponName.find("handwrap") != std::string::npos ||
            weaponName == "fists" ||
            weaponName == "tablet" ||
            weaponName == "shield")
            continue;

        // Preparar nombre para display
        std::string displayName = weaponName;
        if (!displayName.empty()) {
            displayName[0] = std::toupper(displayName[0]);
            std::replace(displayName.begin(), displayName.end(), '_', ' ');
        }

        // Color del item
        RGBs itemColorToUse = GetColorForMode(g_Settings.esp.colorModeDroppedWeapon, g_Settings.esp.speedDroppedWeapon, g_Settings.esp.droppedWeaponColor);

        // Obtener icono
        const char* itemIcon = GetWeaponIcon(weaponName);
        bool hasValidIcon = (itemIcon != nullptr && strlen(itemIcon) > 0);

        // Usar icono si est  activado y disponible
        if (g_Settings.esp.useDroppedWeaponIcons && hasValidIcon) {
            ImGui::PushFont(WeaponIconFont);
            Render::DrawTextIcon(screenPos.x, screenPos.y, itemIcon, itemColorToUse, g_Settings.esp.droppedWeaponIconSize);
            ImGui::PopFont();
        }
        else {
            Render::DrawTextA(screenPos.x, screenPos.y, displayName.c_str(), itemColorToUse);
        }
    }
}

// ==================== WEAPON ICON UTILITIES ====================
const char* GetWeaponIcon(const std::string& weaponName) {
    if (weaponName.empty() || weaponName == "unknown")
        return "";

    std::string normalized = NormalizeWeaponName(weaponName);

    auto it = WeaponIcons.find(normalized);
    if (it != WeaponIcons.end())
        return it->second;

    // Casos especiales
    static const std::unordered_map<std::string, std::string> specialCases = {
        {"hkp2000", "hkp2000"},
        {"p2000", "p2000"},
        {"m4a1", "m4a1"},
        {"m4a4", "m4a4"},
        {"m4a1s", "m4a1_silencer"},
        {"m4a1_s", "m4a1_silencer"},
        {"usps", "usp_silencer"},
        {"usp_s", "usp_silencer"},
        {"galil", "galilar"},
        {"galilar", "galilar"}
    };

    auto special = specialCases.find(normalized);
    if (special != specialCases.end()) {
        it = WeaponIcons.find(special->second);
        if (it != WeaponIcons.end())
            return it->second;
    }

    // Casos gen ricos
    if (normalized.find("knife") != std::string::npos)
        return "]";

    if (normalized.find("glove") != std::string::npos ||
        normalized.find("handwrap") != std::string::npos)
        return "";

    return "";
}

// ==================== NEW ESP FEATURES IMPLEMENTATION ====================

void DrawEnemyFovIndicator(const Vector3& headPos, const Vector3& viewAngles, const view_matrix_t& view_matrix, const RGBs& color, float length, float thickness) {
    Vector3 headScreen = headPos.WTS(view_matrix);
    if (headScreen.z < 0.01f) return;

    float yaw = viewAngles.y * (M_PI / 180.0f);
    float pitch = viewAngles.x * (M_PI / 180.0f);

    Vector3 direction;
    direction.x = cosf(yaw) * cosf(pitch);
    direction.y = sinf(yaw) * cosf(pitch);
    direction.z = sinf(pitch);

    Vector3 endPos;
    endPos.x = headPos.x + direction.x * length;
    endPos.y = headPos.y + direction.y * length;
    endPos.z = headPos.z + direction.z * length;

    Vector3 endScreen = endPos.WTS(view_matrix);
    if (endScreen.z < 0.01f) return;

    if (g_Settings.esp.espOutline) {
        Render::Line(headScreen.x, headScreen.y, endScreen.x, endScreen.y, RGBs{ 0,0,0 }, thickness + 1.0f);
    }
    Render::Line(headScreen.x, headScreen.y, endScreen.x, endScreen.y, color, thickness);
}

void DrawMovementPrediction(const Vector3& origin, const Vector3& velocity, const view_matrix_t& view_matrix, const RGBs& color, float predictionTime, float thickness) {
    Vector3 predictedPos;
    predictedPos.x = origin.x + velocity.x * predictionTime;
    predictedPos.y = origin.y + velocity.y * predictionTime;
    predictedPos.z = origin.z + velocity.z * predictionTime;

    Vector3 originScreen = origin.WTS(view_matrix);
    Vector3 predictedScreen = predictedPos.WTS(view_matrix);

    if (originScreen.z < 0.01f || predictedScreen.z < 0.01f) return;

    if (g_Settings.esp.espOutline) {
        Render::Line(originScreen.x, originScreen.y, predictedScreen.x, predictedScreen.y, RGBs{ 0,0,0 }, thickness + 1.0f);
    }
    Render::Line(originScreen.x, originScreen.y, predictedScreen.x, predictedScreen.y, color, thickness);

    float radius = 3.0f;
    if (g_Settings.esp.espOutline) {
        Render::Circle(predictedScreen.x, predictedScreen.y, radius, RGBs{ 0,0,0 }, thickness + 1.0f);
    }
    Render::Circle(predictedScreen.x, predictedScreen.y, radius, color, thickness);
}

void Draw3DBox(const Vector3& origin, float height, float width, const view_matrix_t& view_matrix, const RGBs& color, float thickness) {
    // Use actual player dimensions in world units (CS2 player is ~72 units tall, ~32 units wide)
    float worldHeight = 72.0f;
    float worldWidth = 32.0f;

    float halfHeight = worldHeight / 2.0f;
    float halfWidth = worldWidth / 2.0f;

    Vector3 corners[8];
    corners[0] = { origin.x - halfWidth, origin.y - halfWidth, origin.z };
    corners[1] = { origin.x + halfWidth, origin.y - halfWidth, origin.z };
    corners[2] = { origin.x + halfWidth, origin.y + halfWidth, origin.z };
    corners[3] = { origin.x - halfWidth, origin.y + halfWidth, origin.z };
    corners[4] = { origin.x - halfWidth, origin.y - halfWidth, origin.z + worldHeight };
    corners[5] = { origin.x + halfWidth, origin.y - halfWidth, origin.z + worldHeight };
    corners[6] = { origin.x + halfWidth, origin.y + halfWidth, origin.z + worldHeight };
    corners[7] = { origin.x - halfWidth, origin.y + halfWidth, origin.z + worldHeight };

    Vector3 worldCorners[8];
    ImVec2 screenCorners[8];
    bool allValid = true;
    for (int i = 0; i < 8; i++) {
        worldCorners[i] = corners[i].WTS(view_matrix);
        if (worldCorners[i].z < 0.01f) allValid = false;
        screenCorners[i] = ImVec2(worldCorners[i].x, worldCorners[i].y);
    }
    if (!allValid) return;

    int connections[12][2] = {
        {0,1}, {1,2}, {2,3}, {3,0}, // bottom
        {4,5}, {5,6}, {6,7}, {7,4}, // top
        {0,4}, {1,5}, {2,6}, {3,7}  // vertical
    };

    for (int i = 0; i < 12; i++) {
        int idx1 = connections[i][0];
        int idx2 = connections[i][1];
        if (g_Settings.esp.espOutline) {
            Render::Line(screenCorners[idx1].x, screenCorners[idx1].y, screenCorners[idx2].x, screenCorners[idx2].y, RGBs{ 0,0,0 }, thickness + 1.0f);
        }
        Render::Line(screenCorners[idx1].x, screenCorners[idx1].y, screenCorners[idx2].x, screenCorners[idx2].y, color, thickness);
    }
}