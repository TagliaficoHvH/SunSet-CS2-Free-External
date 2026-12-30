#include "combat_page.h"
#include "../app_context.h"
#include "../draw_helpers.h"
#include "../ui_widgets.h"
#include "page_helpers.h"
#include "../../cs/settings/Settings.h"
#include "../../cs/memory/memory.h"
#include "../../cs/offsets/offsets.h"
#include "../../legit/aimbot/aimbot.h"
#include <cstdio>
#include <string>
#include <utility>
#include <Windows.h>

extern Memory mem;
extern std::uintptr_t client;

static int KeybindModeToUi(AimbotMode mode)
{
    switch (mode)
    {
    case AimbotMode::Always: return 2;
    case AimbotMode::Hold: return 0;
    case AimbotMode::Toggle: return 1;
    }
    return 0;
}

static AimbotMode AimbotModeFromUi(int mode)
{
    switch (mode)
    {
    case 0: return AimbotMode::Hold;
    case 1: return AimbotMode::Toggle;
    case 2: return AimbotMode::Always;
    }
    return AimbotMode::Hold;
}

static int KeybindModeToUi(TriggerbotMode mode)
{
    switch (mode)
    {
    case TriggerbotMode::Always: return 2;
    case TriggerbotMode::Hold: return 0;
    case TriggerbotMode::Toggle: return 1;
    }
    return 0;
}

static TriggerbotMode TriggerbotModeFromUi(int mode)
{
    switch (mode)
    {
    case 0: return TriggerbotMode::Hold;
    case 1: return TriggerbotMode::Toggle;
    case 2: return TriggerbotMode::Always;
    }
    return TriggerbotMode::Hold;
}

static int KeybindModeToUi(SemiRageMode mode)
{
    switch (mode)
    {
    case SemiRageMode::Hold: return 0;
    case SemiRageMode::Toggle: return 1;
    }
    return 0;
}

static SemiRageMode SemiRageModeFromUi(int mode)
{
    return mode == 1 ? SemiRageMode::Toggle : SemiRageMode::Hold;
}

static int KeybindModeToUi(AutoPeekMode mode)
{
    switch (mode)
    {
    case AutoPeekMode::Hold: return 0;
    case AutoPeekMode::Toggle: return 1;
    }
    return 0;
}

static AutoPeekMode AutoPeekModeFromUi(int mode)
{
    return mode == 1 ? AutoPeekMode::Toggle : AutoPeekMode::Hold;
}

static const char* BoneItems[] = { "Head", "Body", "Nearby", "Smart", "Multi-Hitbox" };
static const char* ColorModeItems[] = { "Static", "Rainbow", "Pulse" };

namespace
{
    static const std::pair<uint16_t, const char*> kWeaponList[] = {
        {1, "Desert Eagle"}, {2, "Dual Berettas"}, {3, "Five-SeveN"}, {4, "Glock"},
        {32, "P2000"}, {36, "P250"}, {30, "Tec-9"}, {61, "USP-S"}, {63, "CZ75-Auto"}, {64, "Revolver"},
        {17, "MAC-10"}, {19, "P90"}, {23, "MP5-SD"}, {24, "UMP-45"}, {26, "PP-Bizon"}, {33, "MP7"}, {34, "MP9"},
        {7, "AK-47"}, {8, "AUG"}, {10, "FAMAS"}, {13, "Galil AR"}, {16, "M4A4"}, {60, "M4A1-S"}, {39, "SG 553"},
        {9, "AWP"}, {11, "G3SG1"}, {38, "SCAR-20"}, {40, "SSG 08"},
        {25, "XM1014"}, {27, "MAG-7"}, {29, "Sawed-Off"}, {35, "Nova"},
        {14, "M249"}, {28, "Negev"}
    };
}

static void DrawHitboxBodyDiagram(HitboxSelection& hitboxes, BoneSelection* boneSel, const ImVec4& accent)
{
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const float avail_w = ImGui::GetContentRegionAvail().x;
    const float diagram_h = 162.0f;

    // Card frame & background
    const ImVec2 p_end(p0.x + avail_w, p0.y + diagram_h);
    draw_list->AddRectFilled(p0, p_end, IM_COL32(10, 14, 24, 180), 6.0f);
    draw_list->AddRect(p0, p_end, IM_COL32(35, 45, 65, 160), 6.0f, 0, 1.0f);

    const float cx = p0.x + avail_w * 0.5f;

    // Anatomical landmarks
    const ImVec2 head_c(cx, p0.y + 16.0f);
    const ImVec2 neck_c(cx, p0.y + 35.0f);
    const ImVec2 chest_c(cx, p0.y + 57.0f);
    const ImVec2 stomach_c(cx, p0.y + 82.0f);
    const ImVec2 pelvis_c(cx, p0.y + 106.0f);
    const ImVec2 arm_l(cx - 30.0f, p0.y + 68.0f);
    const ImVec2 arm_r(cx + 30.0f, p0.y + 68.0f);
    const ImVec2 leg_l(cx - 14.0f, p0.y + 138.0f);
    const ImVec2 leg_r(cx + 14.0f, p0.y + 138.0f);

    // Subtle sci-fi mannequin wireframe
    const ImU32 bodyWire = IM_COL32(40, 52, 75, 200);
    const ImU32 bodyFill = IM_COL32(18, 25, 38, 220);

    // Head
    draw_list->AddCircleFilled(head_c, 10.0f, bodyFill);
    draw_list->AddCircle(head_c, 10.0f, bodyWire, 0, 1.5f);
    draw_list->AddLine(ImVec2(head_c.x - 5.0f, head_c.y + 1.0f), ImVec2(head_c.x + 5.0f, head_c.y + 1.0f), IM_COL32(70, 90, 125, 180), 1.2f);

    // Neck
    draw_list->AddLine(ImVec2(cx, head_c.y + 10.0f), ImVec2(cx, chest_c.y - 12.0f), bodyWire, 2.0f);

    // Chest & Shoulders
    ImVec2 chest_poly[4] = {
        ImVec2(cx - 22.0f, chest_c.y - 10.0f),
        ImVec2(cx + 22.0f, chest_c.y - 10.0f),
        ImVec2(cx + 16.0f, chest_c.y + 12.0f),
        ImVec2(cx - 16.0f, chest_c.y + 12.0f)
    };
    draw_list->AddConvexPolyFilled(chest_poly, 4, bodyFill);
    draw_list->AddPolyline(chest_poly, 4, bodyWire, ImDrawFlags_Closed, 1.5f);

    // Stomach / Abdomen
    ImVec2 stomach_poly[4] = {
        ImVec2(cx - 15.0f, stomach_c.y - 10.0f),
        ImVec2(cx + 15.0f, stomach_c.y - 10.0f),
        ImVec2(cx + 17.0f, stomach_c.y + 10.0f),
        ImVec2(cx - 17.0f, stomach_c.y + 10.0f)
    };
    draw_list->AddConvexPolyFilled(stomach_poly, 4, bodyFill);
    draw_list->AddPolyline(stomach_poly, 4, bodyWire, ImDrawFlags_Closed, 1.5f);

    // Pelvis
    ImVec2 pelvis_poly[4] = {
        ImVec2(cx - 17.0f, pelvis_c.y - 10.0f),
        ImVec2(cx + 17.0f, pelvis_c.y - 10.0f),
        ImVec2(cx + 12.0f, pelvis_c.y + 11.0f),
        ImVec2(cx - 12.0f, pelvis_c.y + 11.0f)
    };
    draw_list->AddConvexPolyFilled(pelvis_poly, 4, bodyFill);
    draw_list->AddPolyline(pelvis_poly, 4, bodyWire, ImDrawFlags_Closed, 1.5f);

    // Arms
    draw_list->AddLine(ImVec2(cx - 22.0f, chest_c.y - 8.0f), arm_l, bodyWire, 2.0f);
    draw_list->AddLine(arm_l, ImVec2(cx - 30.0f, pelvis_c.y + 10.0f), bodyWire, 1.8f);
    draw_list->AddLine(ImVec2(cx + 22.0f, chest_c.y - 8.0f), arm_r, bodyWire, 2.0f);
    draw_list->AddLine(arm_r, ImVec2(cx + 30.0f, pelvis_c.y + 10.0f), bodyWire, 1.8f);

    // Legs
    draw_list->AddLine(ImVec2(cx - 10.0f, pelvis_c.y + 10.0f), leg_l, bodyWire, 2.0f);
    draw_list->AddLine(leg_l, ImVec2(cx - 15.0f, p0.y + 156.0f), bodyWire, 1.8f);
    draw_list->AddLine(ImVec2(cx + 10.0f, pelvis_c.y + 10.0f), leg_r, bodyWire, 2.0f);
    draw_list->AddLine(leg_r, ImVec2(cx + 15.0f, p0.y + 156.0f), bodyWire, 1.8f);

    const ImU32 accentCol = ImGui::ColorConvertFloat4ToU32(accent);
    const ImU32 accentAlpha = (accentCol & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 70);
    const bool windowHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows) && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId);

    // Interactive hotspot node on the body
    auto Node = [&](const ImVec2& pt, bool& active, const char* name, float hitR = 8.5f) {
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        const float dx = mouse.x - pt.x;
        const float dy = mouse.y - pt.y;
        const bool hovered = windowHovered && ((dx * dx + dy * dy) <= (hitR * hitR));

        if (hovered)
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("%s: %s (Click to toggle)", name, active ? "Active" : "Disabled");
            if (ImGui::IsMouseClicked(0))
            {
                active = !active;
                if (boneSel) *boneSel = BoneSelection::MultiHitbox;
            }
        }

        if (active)
        {
            draw_list->AddCircleFilled(pt, hitR + 2.5f, accentAlpha);
            draw_list->AddCircleFilled(pt, hitR - 2.5f, accentCol);
            draw_list->AddCircleFilled(pt, 2.0f, IM_COL32(255, 255, 255, 255));
        }
        else
        {
            const ImU32 border = hovered ? IM_COL32(160, 185, 220, 255) : IM_COL32(65, 80, 110, 200);
            const ImU32 bg = hovered ? IM_COL32(35, 45, 65, 240) : IM_COL32(20, 26, 38, 220);
            draw_list->AddCircleFilled(pt, hitR - 3.0f, bg);
            draw_list->AddCircle(pt, hitR - 3.0f, border, 0, 1.2f);
        }
    };

    // Side toggle buttons + leader lines
    auto SideToggle = [&](float y, const char* label, bool& active, bool isLeft, const ImVec2& nodePt) {
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        const float btn_w = 54.0f;
        const float btn_h = 18.0f;
        const ImVec2 b_min = isLeft ? ImVec2(p0.x + 6.0f, y - btn_h * 0.5f) : ImVec2(p_end.x - btn_w - 6.0f, y - btn_h * 0.5f);
        const ImVec2 b_max(b_min.x + btn_w, b_min.y + btn_h);

        const bool hovered = windowHovered && (mouse.x >= b_min.x && mouse.x <= b_max.x && mouse.y >= b_min.y && mouse.y <= b_max.y);
        if (hovered)
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (ImGui::IsMouseClicked(0))
            {
                active = !active;
                if (boneSel) *boneSel = BoneSelection::MultiHitbox;
            }
        }

        // Leader line with elbow bend
        const ImU32 lineCol = active ? accentCol : (hovered ? IM_COL32(90, 115, 150, 180) : IM_COL32(40, 52, 75, 140));
        const float lineThick = active ? 1.5f : 1.0f;
        const float lineTargetX = isLeft ? b_max.x + 3.0f : b_min.x - 3.0f;
        const float elbowX = (nodePt.x + lineTargetX) * 0.5f;

        draw_list->AddLine(nodePt, ImVec2(elbowX, nodePt.y), lineCol, lineThick);
        draw_list->AddLine(ImVec2(elbowX, nodePt.y), ImVec2(elbowX, y), lineCol, lineThick);
        draw_list->AddLine(ImVec2(elbowX, y), ImVec2(lineTargetX, y), lineCol, lineThick);
        draw_list->AddCircleFilled(ImVec2(lineTargetX, y), 2.0f, lineCol);

        // Button background
        const ImU32 btnBg = active
            ? (hovered ? (accentCol & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 100) : (accentCol & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 60))
            : (hovered ? IM_COL32(28, 38, 56, 230) : IM_COL32(16, 22, 34, 200));
        const ImU32 btnBorder = active ? accentCol : (hovered ? IM_COL32(110, 135, 175, 220) : IM_COL32(45, 58, 82, 160));

        draw_list->AddRectFilled(b_min, b_max, btnBg, 4.0f);
        draw_list->AddRect(b_min, b_max, btnBorder, 4.0f, 0, active ? 1.2f : 1.0f);

        // Centered label with generous padding
        const ImU32 textCol = active ? IM_COL32(255, 255, 255, 255) : (hovered ? IM_COL32(210, 225, 245, 240) : IM_COL32(140, 155, 180, 220));
        const ImVec2 textSz = ImGui::CalcTextSize(label);
        const ImVec2 textPos(
            b_min.x + (btn_w - textSz.x) * 0.5f,
            b_min.y + (btn_h - textSz.y) * 0.5f
        );
        draw_list->AddText(textPos, textCol, label);
    };

    // Draw side toggles and leader lines (perfectly balanced Y spacing)
    // Left side: Neck (36), Arms (68), Stomach (100) -> 32px spacing, 0 overlap!
    SideToggle(p0.y + 36.0f, "Neck", hitboxes.neck, true, ImVec2(neck_c.x - 3.0f, neck_c.y));
    SideToggle(p0.y + 68.0f, "Arms", hitboxes.arms, true, arm_l);
    SideToggle(p0.y + 100.0f, "Stomach", hitboxes.stomach, true, ImVec2(stomach_c.x - 14.0f, stomach_c.y));

    // Right side: Head (20), Chest (56), Pelvis (94), Legs (132) -> 36-38px spacing, 0 overlap!
    SideToggle(p0.y + 20.0f, "Head", hitboxes.head, false, ImVec2(head_c.x + 10.0f, head_c.y));
    SideToggle(p0.y + 56.0f, "Chest", hitboxes.chest, false, ImVec2(chest_c.x + 16.0f, chest_c.y));
    SideToggle(p0.y + 94.0f, "Pelvis", hitboxes.pelvis, false, ImVec2(pelvis_c.x + 14.0f, pelvis_c.y));
    SideToggle(p0.y + 132.0f, "Legs", hitboxes.legs, false, leg_r);

    // Draw clickable body nodes
    Node(head_c, hitboxes.head, "Head (Bone 7)");
    Node(neck_c, hitboxes.neck, "Neck (Bone 6)");
    Node(chest_c, hitboxes.chest, "Chest (Bone 5)");
    Node(stomach_c, hitboxes.stomach, "Stomach (Bone 4)");
    Node(pelvis_c, hitboxes.pelvis, "Pelvis (Bone 2)");
    Node(arm_l, hitboxes.arms, "Left Arm (Bone 10)");
    Node(arm_r, hitboxes.arms, "Right Arm (Bone 14)");
    Node(leg_l, hitboxes.legs, "Left Leg (Bone 21)");
    Node(leg_r, hitboxes.legs, "Right Leg (Bone 18)");

    // Advance cursor past the diagram
    ImGui::Dummy(ImVec2(0.0f, diagram_h + 4.0f));

    // Preset Buttons
    ImGui::PushID(&hitboxes);
    const float btn_w = (avail_w - 18.0f) / 4.0f;
    const float btn_h = 22.0f;
    if (ui::Button("All", ImVec2(btn_w, btn_h), accent))
    {
        hitboxes.head = hitboxes.neck = hitboxes.chest = hitboxes.stomach = hitboxes.pelvis = hitboxes.arms = hitboxes.legs = true;
        if (boneSel) *boneSel = BoneSelection::MultiHitbox;
    }
    ImGui::SameLine(0.0f, 6.0f);
    if (ui::Button("Head", ImVec2(btn_w, btn_h), accent))
    {
        hitboxes.head = true;
        hitboxes.neck = hitboxes.chest = hitboxes.stomach = hitboxes.pelvis = hitboxes.arms = hitboxes.legs = false;
        if (boneSel) *boneSel = BoneSelection::MultiHitbox;
    }
    ImGui::SameLine(0.0f, 6.0f);
    if (ui::Button("Upper", ImVec2(btn_w, btn_h), accent))
    {
        hitboxes.head = hitboxes.neck = hitboxes.chest = true;
        hitboxes.stomach = hitboxes.pelvis = hitboxes.arms = hitboxes.legs = false;
        if (boneSel) *boneSel = BoneSelection::MultiHitbox;
    }
    ImGui::SameLine(0.0f, 6.0f);
    if (ui::Button("Reset", ImVec2(btn_w, btn_h), accent))
    {
        hitboxes.head = hitboxes.chest = true;
        hitboxes.neck = hitboxes.stomach = hitboxes.pelvis = hitboxes.arms = hitboxes.legs = false;
        if (boneSel) *boneSel = BoneSelection::MultiHitbox;
    }
    ImGui::PopID();
}

void DrawCombatPage()
{
    static int selected_subtab = 0;
    constexpr const char* subtabs[] = { "Aimbot", "RCS", "Triggerbot", "Weapons", "Semi-Rage" };
    ui::SubTabs("Combat subtabs", &selected_subtab, subtabs, IM_ARRAYSIZE(subtabs), g_menu_accent);

    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(10.0f, 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 7.0f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, g_child_background_color);

    if (ImGui::BeginTable("##combat_columns", 2,
        ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoSavedSettings,
        ImVec2(0.0f, 0.0f)))
    {
        const float col_height = ImGui::GetContentRegionAvail().y - 6.0f;

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);

        if (selected_subtab == 0)
        {
            ImGui::TableSetColumnIndex(0);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            ImGui::BeginChild("##aimbot_col0", ImVec2(0.0f, col_height), ImGuiChildFlags_None,
                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
            ImGui::PopStyleColor();
            ImGui::PopStyleVar();

            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));
            BeginCard("##aimbot_features", "Aimbot", SidebarIcon::Combat, ImVec2(0.0f, 0.0f));
            {
                int aim_key = static_cast<int>(g_Settings.aimbot.key);
                int aim_mode = KeybindModeToUi(g_Settings.aimbot.mode);
                ui::Checkbox("Enable", &g_Settings.aimbot.enabled, g_menu_accent,
                    ui::CheckboxIcon::None, nullptr, &aim_key, &aim_mode, "Aimbot");
                g_Settings.aimbot.key = static_cast<ImGuiKey>(aim_key);
                g_Settings.aimbot.mode = AimbotModeFromUi(aim_mode);
            }
            ui::Checkbox("Visibility check", &g_Settings.aimbot.visibilityCheck, g_menu_accent);
            ui::Checkbox("Auto wall", &g_Settings.aimbot.autoWall, g_menu_accent);
            if (g_Settings.aimbot.autoWall)
                ui::SliderFloat("Min wallbang dmg", &g_Settings.aimbot.minWallbangDamage,
                    0.0f, 100.0f, g_menu_accent, "%.0f");
            ui::Checkbox("Auto fire", &g_Settings.aimbot.autoFire, g_menu_accent);
            ui::Checkbox("Prediction", &g_Settings.aimbot.prediction, g_menu_accent);
            ui::Checkbox("Micro-jitter", &g_Settings.aimbot.microJitter, g_menu_accent);
            if (g_Settings.aimbot.microJitter)
                ui::SliderFloat("Jitter intensity", &g_Settings.aimbot.microJitterIntensity, 0.1f, 2.0f, g_menu_accent, "%.2f");
            EndCard(0);
            ImGui::PopStyleVar();

            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));
            BeginCard("##aimbot_fov", "FOV Circle", SidebarIcon::Visuals, ImVec2(0.0f, 0.0f));
            ui::Checkbox("Draw FOV", &g_Settings.aimbot.drawFov, g_menu_accent);
            if (g_Settings.aimbot.drawFov)
                ui::Checkbox("Only when aimbot is active", &g_Settings.aimbot.drawFovOnlyWhenActive, g_menu_accent);
            ColorPickerRGB("Color", g_Settings.aimbot.fovColor, g_menu_accent);
            ui::Combo("Color mode", &g_Settings.aimbot.fovColorMode, ColorModeItems, IM_ARRAYSIZE(ColorModeItems), g_menu_accent);
            ui::SliderFloat("Color speed", &g_Settings.aimbot.fovColorSpeed, 0.1f, 5.0f, g_menu_accent, "%.1f");
            EndCard(2);
            ImGui::PopStyleVar();

            ImGui::EndChild();

            ImGui::TableSetColumnIndex(1);
            BeginCard("##aimbot_settings", "Settings", SidebarIcon::Settings, ImVec2(0.0f, col_height));
            ui::SliderFloat("FOV", &g_Settings.aimbot.fov, 0.0f, g_Settings.screen.width / 2.0f, g_menu_accent, "%.0f");
            ui::SliderFloat("Smoothness", &g_Settings.aimbot.smooth, 1.0f, 50.0f, g_menu_accent, "%.1f");
            int bone = static_cast<int>(g_Settings.aimbot.boneSelector);
            if (ui::Combo("Bone", &bone, BoneItems, IM_ARRAYSIZE(BoneItems), g_menu_accent))
                g_Settings.aimbot.boneSelector = static_cast<BoneSelection>(bone);

            if (g_Settings.aimbot.boneSelector == BoneSelection::MultiHitbox)
            {
                ImGui::Spacing();
                DrawHitboxBodyDiagram(g_Settings.aimbot.hitboxes, &g_Settings.aimbot.boneSelector, g_menu_accent);
                ImGui::Spacing();
            }

            EndCard(1);
        }
        else if (selected_subtab == 1)
        {
            static int rcs_selected_weapon = 0;
            static uint16_t rcs_last_detected_weapon = 0;
            static bool rcs_combo_active = false;

            if (offset::dwLocalPlayerPawn && client && mem.IsValid())
            {
                uintptr_t local_pawn = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
                if (local_pawn)
                {
                    uint16_t current_weapon = GetCurrentWeaponIndex(mem, client, local_pawn);
                    if (current_weapon != 0 && current_weapon != rcs_last_detected_weapon && !rcs_combo_active)
                    {
                        rcs_last_detected_weapon = current_weapon;
                        for (int i = 0; i < IM_ARRAYSIZE(kWeaponList); ++i)
                        {
                            if (kWeaponList[i].first == current_weapon)
                            {
                                rcs_selected_weapon = i;
                                break;
                            }
                        }
                    }
                }
            }

            const char* weapon_names[IM_ARRAYSIZE(kWeaponList)];
            for (int i = 0; i < IM_ARRAYSIZE(kWeaponList); ++i)
                weapon_names[i] = kWeaponList[i].second;

            uint16_t weapon_id = kWeaponList[rcs_selected_weapon].first;
            auto& trig_cfg = g_Settings.triggerbot.weaponConfigs[weapon_id];

            ImGui::TableSetColumnIndex(0);
            BeginCard("##rcs_features", "Recoil Control", SidebarIcon::Combat, ImVec2(0.0f, col_height));
            ui::Checkbox("Enable RCS", &g_Settings.rcs.enabled, g_menu_accent);
            ui::SliderInt("Start Bullet", &g_Settings.rcs.startBullet, 0, 5, g_menu_accent);
            ui::SliderFloat("Horizontal Scale", &g_Settings.rcs.yawScale, 0.0f, 2.0f, g_menu_accent, "%.2fx");
            ui::SliderFloat("Vertical Scale", &g_Settings.rcs.pitchScale, 0.0f, 2.0f, g_menu_accent, "%.2fx");
            ui::SliderFloat("Strength", &g_Settings.rcs.strength, 0.0f, 100.0f, g_menu_accent, "%.0f%%");
            EndCard(0);

            ImGui::TableSetColumnIndex(1);
            BeginCard("##rcs_weapon_overrides", "Weapon Profiles", SidebarIcon::Combat, ImVec2(0.0f, col_height));
            ui::Combo("Weapon", &rcs_selected_weapon, weapon_names, IM_ARRAYSIZE(kWeaponList), g_menu_accent);
            rcs_combo_active = ImGui::IsItemActive();
            EndCard(1);
        }
        else if (selected_subtab == 2)
        {
            ImGui::TableSetColumnIndex(0);
            BeginCard("##trigger_features", "Triggerbot", SidebarIcon::Combat, ImVec2(0.0f, 0.0f));
            {
                int trig_key = static_cast<int>(g_Settings.triggerbot.key);
                int trig_mode = KeybindModeToUi(g_Settings.triggerbot.mode);
                ui::Checkbox("Enable", &g_Settings.triggerbot.enabled, g_menu_accent,
                    ui::CheckboxIcon::None, nullptr, &trig_key, &trig_mode, "Triggerbot");
                g_Settings.triggerbot.key = static_cast<ImGuiKey>(trig_key);
                g_Settings.triggerbot.mode = TriggerbotModeFromUi(trig_mode);
            }
            ui::Checkbox("Auto wall", &g_Settings.triggerbot.autoWall, g_menu_accent);
            if (g_Settings.triggerbot.autoWall)
                ui::SliderFloat("Min wallbang dmg", &g_Settings.triggerbot.minWallbangDamage,
                    0.0f, 100.0f, g_menu_accent, "%.0f");
            EndCard(0);

            BeginCard("##trigger_timing", "Timing", SidebarIcon::Settings, ImVec2(0.0f, 0.0f));
            ui::Checkbox("Custom delay", &g_Settings.triggerbot.customDelay, g_menu_accent);
            if (g_Settings.triggerbot.customDelay)
            {
                ui::SliderFloat("Delay before", &g_Settings.triggerbot.delayBefore, 1.0f, 300.0f, g_menu_accent, "%.0f ms");
                ui::SliderFloat("Delay after", &g_Settings.triggerbot.delayAfter, 1.0f, 600.0f, g_menu_accent, "%.0f ms");
            }
            EndCard(1);

            ImGui::TableSetColumnIndex(1);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            ImGui::BeginChild("##trigger_col1", ImVec2(0.0f, col_height), ImGuiChildFlags_None,
                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
            ImGui::PopStyleColor();
            ImGui::PopStyleVar();

            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));
            BeginCard("##autoknife_card", "Auto Knife", SidebarIcon::Combat, ImVec2(0.0f, 0.0f));
            {
                int ak_key = static_cast<int>(g_Settings.autoKnife.key);
                int ak_mode = KeybindModeToUi(g_Settings.autoKnife.mode);
                ui::Checkbox("Enable", &g_Settings.autoKnife.enabled, g_menu_accent,
                    ui::CheckboxIcon::None, nullptr, &ak_key, &ak_mode, "Auto Knife");
                g_Settings.autoKnife.key = static_cast<ImGuiKey>(ak_key);
                g_Settings.autoKnife.mode = TriggerbotModeFromUi(ak_mode);
            }
            ui::SliderFloat("Distance", &g_Settings.autoKnife.distance, 40.0f, 90.0f, g_menu_accent, "%.0f");
            ui::Checkbox("Smart mode", &g_Settings.autoKnife.smartMode, g_menu_accent);
            ui::Checkbox("Team check", &g_Settings.autoKnife.teamCheck, g_menu_accent);
            EndCard(2);
            ImGui::PopStyleVar();

            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));
            BeginCard("##autozeus_card", "Auto Zeus", SidebarIcon::Combat, ImVec2(0.0f, 0.0f));
            {
                int az_key = static_cast<int>(g_Settings.autoZeus.key);
                int az_mode = KeybindModeToUi(g_Settings.autoZeus.mode);
                ui::Checkbox("Enable", &g_Settings.autoZeus.enabled, g_menu_accent,
                    ui::CheckboxIcon::None, nullptr, &az_key, &az_mode, "Auto Zeus");
                g_Settings.autoZeus.key = static_cast<ImGuiKey>(az_key);
                g_Settings.autoZeus.mode = TriggerbotModeFromUi(az_mode);
            }
            ui::SliderFloat("Distance", &g_Settings.autoZeus.distance, 80.0f, 190.0f, g_menu_accent, "%.0f");
            ui::Checkbox("Team check", &g_Settings.autoZeus.teamCheck, g_menu_accent);
            EndCard(3);
            ImGui::PopStyleVar();

            ImGui::EndChild();
        }
        else if (selected_subtab == 3)
        {
            static int selected_weapon = 0;
            static uint16_t last_detected_weapon = 0;
            static bool combo_active = false;

            if (offset::dwLocalPlayerPawn && client && mem.IsValid())
            {
                uintptr_t local_pawn = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
                if (local_pawn)
                {
                    uint16_t current_weapon = GetCurrentWeaponIndex(mem, client, local_pawn);
                    if (current_weapon != 0 && current_weapon != last_detected_weapon && !combo_active)
                    {
                        last_detected_weapon = current_weapon;
                        for (int i = 0; i < IM_ARRAYSIZE(kWeaponList); ++i)
                        {
                            if (kWeaponList[i].first == current_weapon)
                            {
                                selected_weapon = i;
                                break;
                            }
                        }
                    }
                }
            }

            const char* weapon_names[IM_ARRAYSIZE(kWeaponList)];
            for (int i = 0; i < IM_ARRAYSIZE(kWeaponList); ++i)
                weapon_names[i] = kWeaponList[i].second;

            uint16_t weapon_id = kWeaponList[selected_weapon].first;
            auto& aim_cfg = g_Settings.aimbot.weaponConfigs[weapon_id];
            auto& trig_cfg = g_Settings.triggerbot.weaponConfigs[weapon_id];

            ImGui::TableSetColumnIndex(0);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            ImGui::BeginChild("##weapons_col0", ImVec2(0.0f, col_height), ImGuiChildFlags_None,
                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
            ImGui::PopStyleColor();
            ImGui::PopStyleVar();

            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));
            BeginCard("##weapon_select", "Weapon", SidebarIcon::Combat, ImVec2(0.0f, 0.0f));
            ui::Combo("Weapon", &selected_weapon, weapon_names, IM_ARRAYSIZE(kWeaponList), g_menu_accent);
            combo_active = ImGui::IsItemActive();
            bool weapon_enabled = aim_cfg.enabled;
            if (ui::Checkbox("Enabled", &weapon_enabled, g_menu_accent))
            {
                aim_cfg.enabled = weapon_enabled;
                trig_cfg.enabled = weapon_enabled;
            }
            EndCard(0);
            ImGui::PopStyleVar();

            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));
            BeginCard("##weapon_trigger", "Triggerbot", SidebarIcon::Combat, ImVec2(0.0f, 0.0f));
            ui::Checkbox("Custom delay", &trig_cfg.customDelay, g_menu_accent);
            if (trig_cfg.customDelay)
            {
                ui::SliderFloat("Delay before", &trig_cfg.delayBefore, 1.0f, 300.0f, g_menu_accent, "%.0f ms");
                ui::SliderFloat("Delay after", &trig_cfg.delayAfter, 1.0f, 600.0f, g_menu_accent, "%.0f ms");
            }
            EndCard(2);
            ImGui::PopStyleVar();

            ImGui::EndChild();

            ImGui::TableSetColumnIndex(1);
            BeginCard("##weapon_aimbot", "Aimbot Config", SidebarIcon::Combat, ImVec2(0.0f, col_height));
            ui::Checkbox("Visibility check", &aim_cfg.visibilityCheck, g_menu_accent);
            ui::Checkbox("Auto fire", &aim_cfg.autoFire, g_menu_accent);
            ui::Checkbox("Prediction", &aim_cfg.prediction, g_menu_accent);
            ui::Checkbox("Micro-jitter", &aim_cfg.microJitter, g_menu_accent);
            if (aim_cfg.microJitter)
                ui::SliderFloat("Jitter intensity", &aim_cfg.microJitterIntensity, 0.1f, 2.0f, g_menu_accent, "%.2f");
            ui::SliderFloat("FOV", &aim_cfg.fov, 0.0f, g_Settings.screen.width / 2.0f, g_menu_accent, "%.0f");
            ui::SliderFloat("Smoothness", &aim_cfg.smooth, 1.0f, 50.0f, g_menu_accent, "%.1f");
            ui::Checkbox("Custom hitboxes", &aim_cfg.customHitboxes, g_menu_accent);
            if (aim_cfg.customHitboxes)
            {
                ImGui::Spacing();
                DrawHitboxBodyDiagram(aim_cfg.hitboxes, nullptr, g_menu_accent);
                ImGui::Spacing();
            }
            EndCard(1);
        }
        else if (selected_subtab == 4)
        {
            BeginCard("##semirage_features", "Semi-Rage", SidebarIcon::Combat, ImVec2(0.0f, col_height));
            {
                int semi_key = static_cast<int>(g_Settings.semiRage.key);
                int semi_mode = KeybindModeToUi(g_Settings.semiRage.mode);
                ui::Checkbox("Enable", &g_Settings.semiRage.enabled, g_menu_accent,
                    ui::CheckboxIcon::Warning, "Disables aimbot/triggerbot while active",
                    &semi_key, &semi_mode, "Semi-Rage");
                g_Settings.semiRage.key = static_cast<ImGuiKey>(semi_key);
                g_Settings.semiRage.mode = SemiRageModeFromUi(semi_mode);
            }
            ui::Checkbox("Auto stop", &g_Settings.semiRage.autoStop, g_menu_accent);
            ui::Checkbox("Auto wall", &g_Settings.semiRage.autoWall, g_menu_accent);
            if (g_Settings.semiRage.autoWall)
                ui::SliderFloat("Min wallbang dmg", &g_Settings.semiRage.minWallbangDamage,
                    0.0f, 100.0f, g_menu_accent, "%.0f");
            {
                int peek_key = static_cast<int>(g_Settings.semiRage.peekKey);
                int peek_mode = KeybindModeToUi(g_Settings.semiRage.peekMode);
                ui::Checkbox("Auto peek", &g_Settings.semiRage.autoPeek, g_menu_accent,
                    ui::CheckboxIcon::None, nullptr, &peek_key, &peek_mode, "Auto-Peek");
                g_Settings.semiRage.peekKey = static_cast<ImGuiKey>(peek_key);
                g_Settings.semiRage.peekMode = AutoPeekModeFromUi(peek_mode);
            }

            ui::Checkbox("Auto game sensitivity", &g_Settings.semiRage.autoSensitivity, g_menu_accent,
                ui::CheckboxIcon::Info, "Reads CS2 sensitivity automatically");
            if (!g_Settings.semiRage.autoSensitivity)
            {
                ui::SliderFloat("Manual sensitivity", &g_Settings.semiRage.sensitivity,
                    0.1f, 10.0f, g_menu_accent, "%.2f");
            }
            ui::SliderFloat("Max aim angle/tick", &g_Settings.semiRage.maxAimAnglePerTick,
                1.0f, 30.0f, g_menu_accent, "%.1f deg");
            EndCard(0);
        }
        ImGui::EndTable();
    }

    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleVar();
}
