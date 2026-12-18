#include "settings_page.h"
#include "../app_context.h"
#include "../draw_helpers.h"
#include "../ui_widgets.h"
#include "page_helpers.h"
#include "../welcome_screen.h"
#include "../../cs/settings/Settings.h"
#include <Windows.h>
#include <cstdio>
#include <cstring>

static void SectionTitle(const char* title, SidebarIcon icon)
{
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    DrawIcon(ImGui::GetWindowDrawList(), icon,
        ImVec2(pos.x + 7.0f, pos.y + 7.0f), 13.0f,
        ImGui::ColorConvertFloat4ToU32(g_icon_color));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 20.0f);
    ImGui::TextColored(g_normal_color, "%s", title);
}

void DrawSettingsPage()
{
    static int settings_subtab = 0;
    constexpr const char* settings_subtabs[] = { "Title", "Menu", "Colors" };
    ui::SubTabs("Settings subtabs", &settings_subtab, settings_subtabs,
        IM_ARRAYSIZE(settings_subtabs), g_menu_accent);

    constexpr const char* title_effects[] = {
        "Static",
        "Shimmer",
        "Sparkles",
        "Glow",
        "Shimmer + Sparkles",
        "Glow + Sparkles",
        "All effects",
    };

    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(10.0f, 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 7.0f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, g_child_background_color);
    if (ImGui::BeginTable("##settings_columns", 2,
        ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoSavedSettings,
        ImVec2(0.0f, 0.0f)))
    {
        const float col_height = ImGui::GetContentRegionAvail().y - 6.0f;

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        if (settings_subtab == 0)
        {
            BeginCard("##title_appearance", "Title appearance", SidebarIcon::Settings, ImVec2(0.0f, col_height));
            ui::Combo("Title effect", &g_title_effect, title_effects, IM_ARRAYSIZE(title_effects), g_menu_accent);
            ui::ColorPicker("Effect color", &g_title_effect_color, g_menu_accent);
            ui::SliderFloat("Glow intensity", &g_title_glow_intensity, 0.35f, 2.0f,
                g_menu_accent, "%.2f");
            EndCard(0);

            ImGui::TableSetColumnIndex(1);
            BeginCard("##title_animation", "Animation", SidebarIcon::Movement, ImVec2(0.0f, col_height));
            if (ui::Checkbox("Disable animations", &g_disable_animations, g_menu_accent))
                ui::SetAnimationsEnabled(!g_disable_animations);
            ui::SetAnimationsEnabled(!g_disable_animations);
            EndCard(1);
        }
        else if (settings_subtab == 1)
        {
            constexpr const char* menu_effect_options[] = { "Background snow", "Menu snow" };
            BeginCard("##menu_appearance", "Menu appearance", SidebarIcon::Settings, ImVec2(0.0f, col_height));
            ui::MultiCombo("Menu effects", g_menu_effects, menu_effect_options,
                IM_ARRAYSIZE(menu_effect_options), g_menu_accent);
            ui::Checkbox("Mouse trail effect", &g_fatality_mouse_effect, g_menu_accent);
            if (ui::Checkbox("Sound effects", &g_sound_effects, g_menu_accent))
                ui::SetMuted(!g_sound_effects);
            ui::SetMuted(!g_sound_effects);
            ui::SliderFloat("Target FPS", &g_Settings.misc.targetFPS, 30.0f, 1000.0f,
                g_menu_accent, "%.0f");
            EndCard(0);

            ImGui::TableSetColumnIndex(1);
            BeginCard("##utilities", "Utilities", SidebarIcon::User, ImVec2(0.0f, col_height));
            if (ui::Button("Play Welcome Intro", ImVec2(0.0f, 30.0f), g_menu_accent))
                WelcomeScreen::Trigger();
            if (ui::Button("Center menu", ImVec2(0.0f, 30.0f), g_menu_accent))
                g_menu_position = ImVec2(-1.0f, -1.0f);
            if (ui::Button("Reset watermark position", ImVec2(0.0f, 30.0f), g_menu_accent))
            {
                g_Settings.watermarkPos.x = -1.0f;
                g_Settings.watermarkPos.y = -1.0f;
                g_Settings.keybindPos.x = -1.0f;
                g_Settings.keybindPos.y = -1.0f;
            }
            if (ui::Button("Quit SunSet", ImVec2(0.0f, 30.0f), g_menu_accent,
                ui::ButtonStyle::Danger))
                PostQuitMessage(0);
            EndCard(1);
        }
        else
        {
            BeginCard("##color_surfaces", "Surfaces", SidebarIcon::Visuals, ImVec2(0.0f, 0.0f));
            ui::ColorPicker("Menu background", &g_menu_background_color, g_menu_accent);
            ui::ColorPicker("Sidebar background", &g_sidebar_background_color, g_menu_accent);
            ui::ColorPicker("Child background", &g_child_background_color, g_menu_accent);
            ui::ColorPicker("Control background", &g_control_background_color, g_menu_accent);
            ui::ColorPicker("Popup background", &g_popup_background_color, g_menu_accent);
            EndCard(0);
            ImGui::Dummy(ImVec2(0.0f, 9.0f));
            BeginCard("##color_checkboxes", "Checkboxes", SidebarIcon::Settings, ImVec2(0.0f, 0.0f));
            ui::ColorPicker("Checkbox background", &g_checkbox_background_color, g_menu_accent);
            ui::ColorPicker("Checkbox active", &g_checkbox_active_color, g_menu_accent);
            ui::ColorPicker("Checkbox knob", &g_checkbox_knob_color, g_menu_accent);
            ui::ColorPicker("Disabled particles", &g_checkbox_disabled_particle_color, g_menu_accent);
            EndCard(1);

            ImGui::TableSetColumnIndex(1);
            BeginCard("##color_content", "Content", SidebarIcon::Star, ImVec2(0.0f, 0.0f));
            ui::ColorPicker("Accent", &g_menu_accent, g_menu_accent);
            ui::ColorPicker("Icons", &g_icon_color, g_menu_accent);
            ui::ColorPicker("Normal text", &g_normal_color, g_menu_accent);
            ui::ColorPicker("Inactive text", &g_inactive_color, g_menu_accent);
            ui::ColorPicker("Lines and borders", &g_line_color, g_menu_accent);
            EndCard(2);
            ImGui::Dummy(ImVec2(0.0f, 9.0f));
            BeginCard("##color_sliders", "Sliders and particles", SidebarIcon::Movement, ImVec2(0.0f, 0.0f));
            ui::ColorPicker("Slider background", &g_slider_background_color, g_menu_accent);
            ui::ColorPicker("Slider active", &g_slider_active_color, g_menu_accent);
            ui::ColorPicker("Slider knob", &g_slider_knob_color, g_menu_accent);
            ui::ColorPicker("Particles", &g_particle_color, g_menu_accent);
            EndCard(3);
        }
        ImGui::EndTable();
    }
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleVar();
}
