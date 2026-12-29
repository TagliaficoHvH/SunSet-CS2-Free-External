#include "visuals_page.h"
#include "../app_context.h"
#include "../draw_helpers.h"
#include "../ui_widgets.h"
#include "page_helpers.h"
#include "../../cs/settings/Settings.h"
#include "../../legit/chams/chams_meshes.h"
#include "../../legit/vischeck/vischeck_manager.h"
#include <cstdio>

static void EspColorControl(const char* label, RGBs& color, int& mode, float& speed,
    const ImVec4& accent)
{
    ImGui::PushID(label);
    ColorPickerRGB(label, color, accent);
    ui::Combo("Color mode", &mode, ColorModes(), ColorModeCount, accent);
    ui::SliderFloat("Speed", &speed, 0.0f, 5.0f, accent, "%.2f");
    ImGui::PopID();
}

static void RenderVisCheckMapControl(const char* idSuffix) {
    if (VisCheck_HasMap()) {
        ImGui::TextColored(ImVec4(0.35f, 0.9f, 0.45f, 1.0f), "[VisCheck] %s", VisCheck_GetStatus().c_str());
    } else {
        ImGui::TextColored(ImVec4(0.85f, 0.65f, 0.25f, 1.0f), "[VisCheck] %s", VisCheck_GetStatus().c_str());
    }

    std::vector<std::string> availableMaps = VisCheck_GetAvailableMaps();
    std::vector<std::string> options;
    options.push_back("Auto-detect");
    for (const auto& m : availableMaps) {
        options.push_back(m);
    }

    int selectedIdx = 0;
    if (!VisCheck_IsAutoDetect()) {
        std::string cur = VisCheck_GetCurrentMap();
        for (size_t i = 0; i < availableMaps.size(); ++i) {
            if (availableMaps[i] == cur || ("de_" + availableMaps[i]) == cur || 
                (cur.starts_with("de_") && cur.substr(3) == availableMaps[i])) {
                selectedIdx = static_cast<int>(i + 1);
                break;
            }
        }
    }

    std::vector<const char*> comboItems;
    for (const auto& opt : options) {
        comboItems.push_back(opt.c_str());
    }

    std::string comboLabel = std::string("Map##") + idSuffix;
    if (ImGui::Combo(comboLabel.c_str(), &selectedIdx, comboItems.data(), static_cast<int>(comboItems.size()))) {
        if (selectedIdx == 0) {
            VisCheck_SetAutoDetect(true);
        } else if (selectedIdx - 1 < static_cast<int>(availableMaps.size())) {
            VisCheck_SetAutoDetect(false);
            VisCheck_ForceMap(availableMaps[selectedIdx - 1]);
        }
    }
}

static int s_visuals_selected_subtab = 0;

bool IsEspSubtabActive()
{
    return s_visuals_selected_subtab == 0;
}

int GetVisualsSubtab()
{
    return s_visuals_selected_subtab;
}

void DrawVisualsPage()
{
    constexpr const char* subtabs[] = { "ESP", "Chams", "Radar & Crosshair", "Auto-Wall", "Effects", "World" };
    ui::SubTabs("Visuals subtabs", &s_visuals_selected_subtab, subtabs, IM_ARRAYSIZE(subtabs), g_menu_accent);

    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(10.0f, 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 7.0f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, g_child_background_color);

    if (ImGui::BeginTable("##visuals_columns", 2,
        ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoSavedSettings,
        ImVec2(0.0f, 0.0f)))
    {
        const float col_height = ImGui::GetContentRegionAvail().y - 6.0f;

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);

        if (s_visuals_selected_subtab == 0)
        {
            BeginCard("##esp_main", "ESP", SidebarIcon::Visuals, ImVec2(0.0f, 0.0f));
            ui::Checkbox("Enable", &g_Settings.esp.enabled, g_menu_accent);
            ui::Checkbox("ESP preview", &g_Settings.esp.showPreview, g_menu_accent);
            ui::Checkbox("Box", &g_Settings.esp.box, g_menu_accent);
            ui::Checkbox("3D Box", &g_Settings.esp.box3D, g_menu_accent);
            ui::SliderFloat("3D box thickness", &g_Settings.esp.box3DThickness, 1.0f, 5.0f, g_menu_accent, "%.1f");
            ui::Checkbox("Visible check", &g_Settings.esp.visibleCheck, g_menu_accent);
            ui::Checkbox("Skeleton", &g_Settings.esp.skeleton, g_menu_accent);
            ui::SliderFloat("Skeleton thickness", &g_Settings.esp.skeletonLineThickness, 1.0f, 5.0f, g_menu_accent, "%.1f");
            ui::Checkbox("Draw backtrack", &g_Settings.backtrack.drawSkeleton, g_menu_accent);
            ui::SliderFloat("Backtrack thickness", &g_Settings.backtrack.skeletonThickness, 1.0f, 5.0f, g_menu_accent, "%.1f");
            ui::Checkbox("Health bar", &g_Settings.esp.health, g_menu_accent);
            ui::Checkbox("Health text", &g_Settings.esp.healTextEsp, g_menu_accent);
            ui::Checkbox("Name", &g_Settings.esp.nameEsp, g_menu_accent);
            ui::Checkbox("Weapon", &g_Settings.esp.weaponEsp, g_menu_accent);
            ui::Checkbox("Weapon icons", &g_Settings.esp.useWeaponIcons, g_menu_accent);
            ui::SliderFloat("Weapon icon size", &g_Settings.esp.weaponIconSize, 5.0f, 30.0f, g_menu_accent, "%.0f");
            EndCard(0);

            ImGui::TableSetColumnIndex(1);
            BeginCard("##esp_extra", "Extra ESP", SidebarIcon::Visuals, ImVec2(0.0f, 0.0f));
            ui::Checkbox("Dropped weapons", &g_Settings.esp.droppedWeapon, g_menu_accent);
            ui::Checkbox("Dropped weapon icons", &g_Settings.esp.useDroppedWeaponIcons, g_menu_accent);
            ui::SliderFloat("Dropped icon size", &g_Settings.esp.droppedWeaponIconSize, 5.0f, 30.0f, g_menu_accent, "%.0f");
            ui::Checkbox("C4 carrier", &g_Settings.esp.c4Carrier, g_menu_accent);
            ui::Checkbox("C4 carrier icon", &g_Settings.esp.useC4Icon, g_menu_accent);
            ui::SliderFloat("C4 icon size", &g_Settings.esp.c4IconSize, 5.0f, 30.0f, g_menu_accent, "%.0f");
            ui::Checkbox("Planted C4", &g_Settings.esp.plantedC4, g_menu_accent);
            ui::Checkbox("Planted C4 info", &g_Settings.esp.plantedC4Info, g_menu_accent);
            ui::Checkbox("Planted C4 timer", &g_Settings.esp.showPlantedC4Timer, g_menu_accent);
            ui::Checkbox("Planted C4 defuse status", &g_Settings.esp.showPlantedC4DefuseStatus, g_menu_accent);
            ui::Checkbox("Planted C4 defuse time", &g_Settings.esp.showPlantedC4DefuseTime, g_menu_accent);
            ui::Checkbox("Planted C4 site", &g_Settings.esp.showPlantedC4Site, g_menu_accent);
            ui::Checkbox("Money", &g_Settings.esp.money, g_menu_accent);
            ui::Checkbox("Helmet", &g_Settings.esp.helmet, g_menu_accent);
            ui::Checkbox("Defuse kit", &g_Settings.esp.defuseKit, g_menu_accent);
            ui::Checkbox("Distance", &g_Settings.esp.distanceEsp, g_menu_accent);
            ui::Checkbox("Sound ESP", &g_Settings.esp.soundEsp, g_menu_accent);
            if (g_Settings.esp.soundEsp) {
                ui::SliderFloat("Sound max dist", &g_Settings.esp.soundEspMaxDist, 5.0f, 60.0f, g_menu_accent, "%.0fm");
                ui::SliderFloat("Sound radius", &g_Settings.esp.soundEspRadius, 10.0f, 100.0f, g_menu_accent, "%.0fpx");
                ui::SliderFloat("Sound speed", &g_Settings.esp.soundEspSpeed, 0.2f, 3.0f, g_menu_accent, "%.1fx");
            }
            ui::Checkbox("Out of FOV arrows", &g_Settings.esp.outOfFovArrows, g_menu_accent);
            if (g_Settings.esp.outOfFovArrows) {
                ui::Checkbox("Overlap prevention", &g_Settings.esp.arrowOverlapPrevention, g_menu_accent);
                ui::SliderFloat("Arrow size", &g_Settings.esp.arrowSize, 5.0f, 30.0f, g_menu_accent, "%.0fpx");
                ui::SliderFloat("Arrow radius", &g_Settings.esp.arrowDistance, 50.0f, 400.0f, g_menu_accent, "%.0fpx");
            }
            EndCard(1);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            BeginCard("##esp_flags", "Player Flags", SidebarIcon::Visuals, ImVec2(0.0f, 0.0f));
            ui::Checkbox("Player flags", &g_Settings.esp.playerFlags, g_menu_accent);
            ui::Checkbox("Scoped", &g_Settings.esp.flagScoped, g_menu_accent);
            ui::Checkbox("Flashed", &g_Settings.esp.flagFlashed, g_menu_accent);
            ui::Checkbox("Ducking", &g_Settings.esp.flagDucking, g_menu_accent);
            ui::Checkbox("Reloading", &g_Settings.esp.flagReloading, g_menu_accent);
            ui::Checkbox("Defusing", &g_Settings.esp.flagDefusing, g_menu_accent);
            ui::Checkbox("Planting", &g_Settings.esp.flagPlanting, g_menu_accent);
            ui::SliderFloat("Flags font size", &g_Settings.esp.playerFlagsFontSize, 8.0f, 24.0f, g_menu_accent, "%.0f");
            EndCard(2);

            ImGui::TableSetColumnIndex(1);
            BeginCard("##esp_colors", "ESP Colors", SidebarIcon::Visuals, ImVec2(0.0f, 0.0f));
            EspColorControl("Visible color", g_Settings.esp.visibleBoxColor,
                g_Settings.esp.colorModeVisibleBox, g_Settings.esp.speedVisibleBox, g_menu_accent);
            EspColorControl("Skeleton", g_Settings.esp.skeletonColor,
                g_Settings.esp.colorModeSkeleton, g_Settings.esp.speedSkeleton, g_menu_accent);
            EspColorControl("Box", g_Settings.esp.boxColor,
                g_Settings.esp.colorModeBox, g_Settings.esp.speedBox, g_menu_accent);
            EspColorControl("Health", g_Settings.esp.healthColor,
                g_Settings.esp.colorModeHealth, g_Settings.esp.speedHealth, g_menu_accent);
            EspColorControl("Name", g_Settings.esp.nameColor,
                g_Settings.esp.colorModeNameEsp, g_Settings.esp.speedNameEsp, g_menu_accent);
            EspColorControl("Weapon", g_Settings.esp.weaponColor,
                g_Settings.esp.colorModeWeaponEsp, g_Settings.esp.speedWeaponEsp, g_menu_accent);
            EspColorControl("Sound", g_Settings.esp.soundEspColor,
                g_Settings.esp.colorModeSoundEsp, g_Settings.esp.speedSoundEsp, g_menu_accent);
            EspColorControl("Arrow", g_Settings.esp.arrowColor,
                g_Settings.esp.colorModeArrows, g_Settings.esp.speedArrows, g_menu_accent);
            EspColorControl("Backtrack", g_Settings.backtrack.skeletonColor,
                g_Settings.backtrack.colorMode, g_Settings.backtrack.colorSpeed, g_menu_accent);
            EndCard(3);
        }
        else if (s_visuals_selected_subtab == 1)
        {
            BeginCard("##chams_main", "Chams", SidebarIcon::Visuals, ImVec2(0.0f, col_height));
            ui::Checkbox("Enable", &g_Settings.chams.enabled, g_menu_accent);
            if (chams::g_chams_meshes.ready()) {
                ImGui::TextColored(ImVec4(0.35f, 0.9f, 0.45f, 1.0f), "Loaded meshes: %zu", chams::g_chams_meshes.loaded_count());
            } else {
                ImGui::TextColored(ImVec4(0.9f, 0.35f, 0.35f, 1.0f), "No meshes loaded (check meshes/ folder)");
            }
            RenderVisCheckMapControl("chams");
            ui::Checkbox("Wireframe", &g_Settings.chams.wireframe, g_menu_accent);
            if (g_Settings.chams.wireframe) {
                ui::SliderFloat("Wireframe density", &g_Settings.chams.wireframeAlpha, 0.05f, 1.0f, g_menu_accent, "%.2f");
            }
            ui::SliderFloat("Visible alpha", &g_Settings.chams.visibleAlpha, 0.0f, 1.0f, g_menu_accent, "%.2f");
            ui::SliderFloat("Occluded alpha", &g_Settings.chams.occludedAlpha, 0.0f, 1.0f, g_menu_accent, "%.2f");
            ui::Checkbox("Wallbang chams", &g_Settings.chams.wallbangChams, g_menu_accent);
            if (g_Settings.chams.wallbangChams) {
                ui::SliderFloat("Wallbang alpha", &g_Settings.chams.wallbangAlpha, 0.0f, 1.0f, g_menu_accent, "%.2f");
            }
            ui::Checkbox("Smooth transition", &g_Settings.chams.smoothTransition, g_menu_accent);
            if (g_Settings.chams.smoothTransition) {
                ui::SliderFloat("Transition speed", &g_Settings.chams.transitionSpeed, 2.0f, 30.0f, g_menu_accent, "%.1f");
            }
            EndCard(0);

            ImGui::TableSetColumnIndex(1);
            BeginCard("##chams_colors", "Chams Colors", SidebarIcon::Visuals, ImVec2(0.0f, col_height));
            EspColorControl("Visible color", g_Settings.chams.visibleColor,
                g_Settings.chams.colorModeVisible, g_Settings.chams.speedVisible, g_menu_accent);
            EspColorControl("Occluded color", g_Settings.chams.occludedColor,
                g_Settings.chams.colorModeOccluded, g_Settings.chams.speedOccluded, g_menu_accent);
            if (g_Settings.chams.wallbangChams) {
                ColorPickerRGB("Wallbang color", g_Settings.chams.wallbangColor, g_menu_accent);
            }
            EndCard(1);
        }
        else if (s_visuals_selected_subtab == 2)
        {
            BeginCard("##radar", "Radar", SidebarIcon::World, ImVec2(0.0f, 0.0f));
            ui::Checkbox("Enable", &g_Settings.radar.enabled, g_menu_accent);
            ui::Checkbox("Show teammates", &g_Settings.radar.showTeammates, g_menu_accent);
            ui::Checkbox("Show enemies", &g_Settings.radar.showEnemies, g_menu_accent);
            EndCard(0);

            ImGui::TableSetColumnIndex(1);
            BeginCard("##crosshair", "Crosshair", SidebarIcon::Visuals, ImVec2(0.0f, col_height));
            ui::Checkbox("Enable", &g_Settings.crosshair.enabled, g_menu_accent);
            ui::Checkbox("Force sniper crosshair", &g_Settings.crosshair.forceSniperCrosshair, g_menu_accent);
            ui::SliderFloat("Length", &g_Settings.crosshair.length, 1.0f, 30.0f, g_menu_accent, "%.0f");
            ui::SliderFloat("Thickness", &g_Settings.crosshair.thickness, 1.0f, 10.0f, g_menu_accent, "%.0f");
            ColorPickerRGB("Color", g_Settings.crosshair.crosshairColor, g_menu_accent);
            ui::Combo("Color mode", &g_Settings.crosshair.crosshairColorMode, ColorModes(), ColorModeCount, g_menu_accent);
            ui::SliderFloat("Color speed", &g_Settings.crosshair.crosshairColorSpeed, 0.1f, 5.0f, g_menu_accent, "%.1f");
            EndCard(1);
        }
        else if (s_visuals_selected_subtab == 3)
        {
            BeginCard("##esp_autowall", "Auto-Wall ESP", SidebarIcon::Visuals, ImVec2(0.0f, col_height));
            ui::Checkbox("Wallbang ESP", &g_Settings.esp.wallbangEsp, g_menu_accent);
            if (g_Settings.esp.wallbangEsp) {
                ui::Checkbox("Damage estimate", &g_Settings.esp.wallbangDamage, g_menu_accent);
                ui::Checkbox("Box icon", &g_Settings.esp.wallbangIcon, g_menu_accent);
                ui::Checkbox("Dim skeleton", &g_Settings.esp.wallbangSkeleton, g_menu_accent);
                EspColorControl("Wallbang color", g_Settings.esp.wallbangColor,
                    g_Settings.esp.colorModeWallbang, g_Settings.esp.speedWallbang, g_menu_accent);
            }
            EndCard(0);

            ImGui::TableSetColumnIndex(1);
            BeginCard("##esp_penind", "Penetration Indicator", SidebarIcon::World, ImVec2(0.0f, col_height));
            ui::Checkbox("Enable", &g_Settings.esp.penIndicator, g_menu_accent);
            if (g_Settings.esp.penIndicator) {
                ui::SliderFloat("Radius", &g_Settings.esp.penIndicatorRadius, 8.0f, 40.0f, g_menu_accent, "%.0fpx");
                ui::SliderFloat("Range", &g_Settings.esp.penIndicatorRange, 200.0f, 3000.0f, g_menu_accent, "%.0fu");
                ui::Checkbox("Damage estimate", &g_Settings.esp.penIndicatorDamage, g_menu_accent);
                ui::Checkbox("Show all penetrable walls", &g_Settings.esp.penIndicatorIgnoreEnemy, g_menu_accent);
                ColorPickerRGB("Wallbang color", g_Settings.esp.penWallbangColor, g_menu_accent);
                ColorPickerRGB("Blocked color", g_Settings.esp.penBlockedColor, g_menu_accent);
            }
            EndCard(1);
        }
        else if (s_visuals_selected_subtab == 4)
        {
            BeginCard("##hitmarkers", "Hit Markers", SidebarIcon::Visuals, ImVec2(0.0f, col_height));
            ui::Checkbox("Enable", &g_Settings.hitMarkers.enabled, g_menu_accent);
            ui::Checkbox("Damage numbers", &g_Settings.hitMarkers.damageNumbers, g_menu_accent);
            ui::Checkbox("World hit marker", &g_Settings.hitMarkers.worldHitMarker, g_menu_accent);
            ui::SliderFloat("Duration", &g_Settings.hitMarkers.duration, 0.1f, 3.0f, g_menu_accent, "%.1f");
            ui::SliderFloat("Size", &g_Settings.hitMarkers.size, 5.0f, 40.0f, g_menu_accent, "%.0f");
            ui::SliderFloat("Thickness", &g_Settings.hitMarkers.thickness, 1.0f, 5.0f, g_menu_accent, "%.0f");
            ui::SliderFloat("Gap", &g_Settings.hitMarkers.gap, 0.0f, 20.0f, g_menu_accent, "%.0f");
            ColorPickerRGB("Color", g_Settings.hitMarkers.color, g_menu_accent);
            ColorPickerRGB("Kill color", g_Settings.hitMarkers.killColor, g_menu_accent);
            ColorPickerRGB("Headshot color", g_Settings.hitMarkers.headshotColor, g_menu_accent);
            EndCard(0);

            ImGui::TableSetColumnIndex(1);
            BeginCard("##damage_numbers", "Damage Numbers", SidebarIcon::Visuals, ImVec2(0.0f, col_height));
            ui::SliderFloat("Number size", &g_Settings.hitMarkers.numberSize, 8.0f, 32.0f, g_menu_accent, "%.0f");
            ui::SliderFloat("Rise speed", &g_Settings.hitMarkers.numberRiseSpeed, 10.0f, 200.0f, g_menu_accent, "%.0f");
            ui::SliderFloat("Number duration", &g_Settings.hitMarkers.numberDuration, 0.5f, 3.0f, g_menu_accent, "%.1f");
            ColorPickerRGB("Damage color", g_Settings.hitMarkers.damageNumberColor, g_menu_accent);
            EndCard(1);
        }
        else if (s_visuals_selected_subtab == 5)
        {
            BeginCard("##spectators", "Spectator List", SidebarIcon::User, ImVec2(0.0f, 0.0f));
            ui::Checkbox("Enable", &g_Settings.spectatorList.enabled, g_menu_accent);
            ui::Checkbox("Show mode", &g_Settings.spectatorList.showMode, g_menu_accent);
            ColorPickerRGB("Text color", g_Settings.spectatorList.textColor, g_menu_accent);
            ImVec4 bg = g_Settings.spectatorList.bgColor;
            if (ui::ColorPicker("Background", &bg, g_menu_accent))
                g_Settings.spectatorList.bgColor = bg;
            ui::SliderFloat("Position X", &g_Settings.spectatorList.posX, 0.0f, g_Settings.screen.width, g_menu_accent, "%.0f");
            ui::SliderFloat("Position Y", &g_Settings.spectatorList.posY, 0.0f, g_Settings.screen.height, g_menu_accent, "%.0f");
            EndCard(0);

            ImGui::TableSetColumnIndex(1);
            BeginCard("##smoke_timers", "Grenade Timers", SidebarIcon::World, ImVec2(0.0f, 0.0f));
            ui::Checkbox("Enable", &g_Settings.smokeTimer.enabled, g_menu_accent);
            ui::Checkbox("Show timer", &g_Settings.smokeTimer.showTimer, g_menu_accent);
            ui::Checkbox("Show smoke", &g_Settings.smokeTimer.showSmoke, g_menu_accent);
            ui::Checkbox("Show fire", &g_Settings.smokeTimer.showFire, g_menu_accent);
            ui::Checkbox("Show HE", &g_Settings.smokeTimer.showHe, g_menu_accent);
            ui::Checkbox("Show flash", &g_Settings.smokeTimer.showFlash, g_menu_accent);
            ui::Checkbox("Show decoy", &g_Settings.smokeTimer.showDecoy, g_menu_accent);
            ui::Checkbox("Show icon", &g_Settings.smokeTimer.showIcon, g_menu_accent);
            ui::Checkbox("Show progress", &g_Settings.smokeTimer.showProgressBar, g_menu_accent);
            ui::Checkbox("Show distance", &g_Settings.smokeTimer.showDistance, g_menu_accent);
            ui::Checkbox("Show world circle", &g_Settings.smokeTimer.showWorldCircle, g_menu_accent);
            ui::Checkbox("Show warning", &g_Settings.smokeTimer.showWarning, g_menu_accent);
            ui::Checkbox("Show trajectory", &g_Settings.smokeTimer.showTrajectory, g_menu_accent);
            ui::SliderFloat("Scale", &g_Settings.smokeTimer.scale, 0.5f, 2.0f, g_menu_accent, "%.1f");
            ColorPickerRGB("Smoke", g_Settings.smokeTimer.smokeColor, g_menu_accent);
            ColorPickerRGB("Fire", g_Settings.smokeTimer.fireColor, g_menu_accent);
            ColorPickerRGB("HE", g_Settings.smokeTimer.heColor, g_menu_accent);
            ColorPickerRGB("Flash", g_Settings.smokeTimer.flashColor, g_menu_accent);
            ColorPickerRGB("Decoy", g_Settings.smokeTimer.decoyColor, g_menu_accent);
            EndCard(1);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            BeginCard("##grenade_pred", "Grenade Prediction", SidebarIcon::World, ImVec2(0.0f, 0.0f));
            {
                int grenade_key = static_cast<int>(g_Settings.grenadePred.key);
                int grenade_mode_ui = g_Settings.grenadePred.mode == 0 ? 2 : 0;
                ui::Checkbox("Enable", &g_Settings.grenadePred.enabled, g_menu_accent,
                    ui::CheckboxIcon::None, nullptr, &grenade_key, &grenade_mode_ui, "Grenade Pred");
                g_Settings.grenadePred.key = static_cast<ImGuiKey>(grenade_key);
                g_Settings.grenadePred.mode = (grenade_mode_ui == 2) ? 0 : 1;
            }
            EndCard(2);

            ImGui::TableSetColumnIndex(1);
            BeginCard("##viewmodel", "View Model", SidebarIcon::Visuals, ImVec2(0.0f, 0.0f));
            ui::Checkbox("Enable", &g_Settings.viewModel.enabled, g_menu_accent);
            ui::SliderInt("FOV", &g_Settings.viewModel.fov, 60, 150, g_menu_accent);
            EndCard(3);
        }

        ImGui::EndTable();
    }

    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleVar();
}
