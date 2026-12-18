#include "menu.h"
#include "app_context.h"
#include "draw_helpers.h"
#include "types.h"
#include "ui_widgets.h"
#include "../Core/AppState.h"
#include "../ImGui/imgui_internal.h"

#include "pages/home_page.h"
#include "pages/combat_page.h"
#include "pages/visuals_page.h"
#include "pages/misc_page.h"
#include "pages/configs_page.h"
#include "pages/settings_page.h"
#include "pages/esp_preview.h"
#include "welcome_screen.h"
#include "../cs/settings/Settings.h"
#include "../cs/offsets/OffsetUpdater.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

extern ImFont* g_UiFont;
extern ImFont* g_UiFontBold;

static void ApplyMenuTransitionToDrawList(
    ImDrawList* draw_list, float opacity, const ImVec2& center, float scale, bool transform_position)
{
    if (draw_list == nullptr)
        return;

    for (ImDrawVert& vertex : draw_list->VtxBuffer)
    {
        if (transform_position)
        {
            vertex.pos.x = center.x + (vertex.pos.x - center.x) * scale;
            vertex.pos.y = center.y + (vertex.pos.y - center.y) * scale;
        }
        const unsigned int alpha = (vertex.col >> IM_COL32_A_SHIFT) & 0xFFU;
        const unsigned int faded_alpha = static_cast<unsigned int>(alpha * opacity + 0.5f);
        vertex.col = (vertex.col & ~IM_COL32_A_MASK) | (faded_alpha << IM_COL32_A_SHIFT);
    }

    if (!transform_position)
        return;
    for (ImDrawCmd& command : draw_list->CmdBuffer)
    {
        command.ClipRect.x = center.x + (command.ClipRect.x - center.x) * scale;
        command.ClipRect.y = center.y + (command.ClipRect.y - center.y) * scale;
        command.ClipRect.z = center.x + (command.ClipRect.z - center.x) * scale;
        command.ClipRect.w = center.y + (command.ClipRect.w - center.y) * scale;
    }
}

static void ApplyMenuTransition(float visibility)
{
    const float eased = visibility * visibility * (3.0f - 2.0f * visibility);
    const float scale = 0.955f + 0.045f * eased;
    const ImVec2 menu_size(k_menu_width * g_ui_scale, k_menu_height * g_ui_scale);
    const ImVec2 center(
        g_menu_position.x + menu_size.x * 0.5f,
        g_menu_position.y + menu_size.y * 0.5f);

    ImGuiContext& context = *ImGui::GetCurrentContext();
    for (ImGuiWindow* window : context.Windows)
    {
        if (window != nullptr && window->Active)
            ApplyMenuTransitionToDrawList(window->DrawList, eased, center, scale, true);
    }
    ApplyMenuTransitionToDrawList(ImGui::GetBackgroundDrawList(), eased, center, 1.0f, false);
    ApplyMenuTransitionToDrawList(ImGui::GetForegroundDrawList(), eased, center, 1.0f, false);
}

void DrawGuiV2Menu()
{
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    HWND hwnd = static_cast<HWND>(viewport->PlatformHandleRaw);

    // Never show the menu (or welcome) if offsets failed to load:
    // every feature would read from null/garbage addresses.
    if (!OffsetUpdater::WasDownloaded())
    {
        const ImVec2 p0 = viewport->WorkPos;
        const ImVec2 p1(p0.x + viewport->WorkSize.x, p0.y + viewport->WorkSize.y);
        const ImVec2 center(p0.x + viewport->WorkSize.x * 0.5f, p0.y + viewport->WorkSize.y * 0.5f);

        ImDrawList* dl = ImGui::GetForegroundDrawList();
        dl->AddRectFilled(p0, p1, IM_COL32(10, 5, 8, 255));

        ImFont* titleFont = g_UiFontBold ? g_UiFontBold : ImGui::GetFont();
        ImFont* bodyFont = g_UiFont ? g_UiFont : ImGui::GetFont();
        const float titleSize = 24.0f * g_ui_scale;
        const float bodySize = 15.0f * g_ui_scale;

        const char* title = "OFFSET DUMP FAILED";
        const char* line1 = "cs2-dumper.exe could not generate the offsets.";
        const char* line2 = "Make sure CS2 is fully loaded, then restart SunSet CS2.";

        const ImVec2 titleSz = titleFont->CalcTextSizeA(titleSize, FLT_MAX, 0.0f, title);
        const ImVec2 line1Sz = bodyFont->CalcTextSizeA(bodySize, FLT_MAX, 0.0f, line1);
        const ImVec2 line2Sz = bodyFont->CalcTextSizeA(bodySize, FLT_MAX, 0.0f, line2);

        dl->AddText(titleFont, titleSize,
            ImVec2(center.x - titleSz.x * 0.5f, center.y - 46.0f * g_ui_scale),
            IM_COL32(255, 120, 40, 255), title);
        dl->AddText(bodyFont, bodySize,
            ImVec2(center.x - line1Sz.x * 0.5f, center.y + 4.0f * g_ui_scale),
            IM_COL32(230, 220, 225, 255), line1);
        dl->AddText(bodyFont, bodySize,
            ImVec2(center.x - line2Sz.x * 0.5f, center.y + 30.0f * g_ui_scale),
            IM_COL32(200, 180, 185, 255), line2);
        return;
    }

    if (g_AppState.welcomeActive)
    {
        if (WelcomeScreen::Render(hwnd))
            return;
    }

    static int selected_item = 0;
    static float menu_visibility = 0.0f;

    const float target_visibility = g_AppState.guiActive ? 1.0f : 0.0f;
    if (g_disable_animations)
    {
        menu_visibility = target_visibility;
    }
    else
    {
        const float step = ImGui::GetIO().DeltaTime / 0.22f;
        if (menu_visibility < target_visibility)
            menu_visibility = std::min(target_visibility, menu_visibility + step);
        else if (menu_visibility > target_visibility)
            menu_visibility = std::max(target_visibility, menu_visibility - step);
    }

    ui::SetAnimationsEnabled(!g_disable_animations);
    ui::SetMuted(!g_sound_effects);

    const ImGuiStyle previous_style = ImGui::GetStyle();
    ApplyStyle(1.0f);
    ImGui::PushFont(ImGui::GetIO().FontDefault);

    ImGuiStyle& live_style = ImGui::GetStyle();
    live_style.Colors[ImGuiCol_Text] = g_normal_color;
    live_style.Colors[ImGuiCol_TextDisabled] = g_inactive_color;
    live_style.Colors[ImGuiCol_Separator] = g_line_color;
    live_style.Colors[ImGuiCol_Border] = g_line_color;
    live_style.Colors[ImGuiCol_PopupBg] = g_popup_background_color;
    live_style.Colors[ImGuiCol_ScrollbarGrabActive] = g_menu_accent;

    const ImVec2 menu_size(k_menu_width * g_ui_scale, k_menu_height * g_ui_scale);
    if (g_menu_position.x < 0.0f || g_menu_position.y < 0.0f)
    {
        g_menu_position = ImVec2(
            viewport->WorkPos.x + (viewport->WorkSize.x - menu_size.x) * 0.5f,
            viewport->WorkPos.y + (viewport->WorkSize.y - menu_size.y) * 0.5f);
    }
    g_menu_position.x = std::clamp(g_menu_position.x,
        viewport->WorkPos.x,
        viewport->WorkPos.x + std::max(0.0f, viewport->WorkSize.x - menu_size.x));
    g_menu_position.y = std::clamp(g_menu_position.y,
        viewport->WorkPos.y,
        viewport->WorkPos.y + std::max(0.0f, viewport->WorkSize.y - menu_size.y));
    const ImVec2 menu_position = g_menu_position;

    static ImVec2 blurred_menu_position(-10000.0f, -10000.0f);
    if (menu_visibility > 0.001f &&
        (std::abs(blurred_menu_position.x - menu_position.x) > 0.5f ||
            std::abs(blurred_menu_position.y - menu_position.y) > 0.5f))
    {
        EnableSidebarBlur(static_cast<HWND>(viewport->PlatformHandleRaw));
        blurred_menu_position = menu_position;
    }

    if (menu_visibility > 0.001f)
    {
        DrawSnowEffect(
            viewport->WorkPos,
            ImVec2(viewport->WorkPos.x + viewport->WorkSize.x, viewport->WorkPos.y + viewport->WorkSize.y),
            menu_position,
            ImVec2(menu_position.x + menu_size.x, menu_position.y + menu_size.y));

        ImGui::SetNextWindowPos(menu_position);
        ImGui::SetNextWindowSize(menu_size);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::Begin(
            "##MainWindow",
            nullptr,
            ImGuiWindowFlags_NoTitleBar |
            ImGuiWindowFlags_NoBackground |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse);

    ImDrawList* window_draw_list = ImGui::GetWindowDrawList();
    const ImVec2 window_min = ImGui::GetWindowPos();
    window_draw_list->AddRectFilled(
        ImVec2(window_min.x + 205.0f, window_min.y),
        ImVec2(window_min.x + ImGui::GetWindowWidth(), window_min.y + ImGui::GetWindowHeight()),
        ImGui::ColorConvertFloat4ToU32(g_menu_background_color),
        12.0f,
        ImDrawFlags_RoundCornersRight);
    window_draw_list->AddRectFilled(
        window_min,
        ImVec2(window_min.x + 205.0f, window_min.y + ImGui::GetWindowHeight()),
        ImGui::ColorConvertFloat4ToU32(g_sidebar_background_color),
        12.0f,
        ImDrawFlags_RoundCornersLeft);

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(28.0f, 28.0f));
    ImGui::BeginChild("Sidebar", ImVec2(205.0f, 0.0f), ImGuiChildFlags_AlwaysUseWindowPadding,
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    {
        ImFont* title_font = g_UiFontBold ? g_UiFontBold : (g_UiFont ? g_UiFont : ImGui::GetFont());
        ImGui::PushFont(title_font);
        ImGui::SetWindowFontScale(30.0f / title_font->LegacySize);
        DrawAnimatedTitle("SunSet");
        ImGui::SetWindowFontScale(1.0f);
        ImGui::PopFont();
    }

    ImGui::PushStyleColor(ImGuiCol_Text, g_normal_color);
    {
        ImFont* subtitle_font = g_UiFont ? g_UiFont : ImGui::GetFont();
        ImGui::PushFont(subtitle_font);
        ImGui::SetWindowFontScale(16.0f / subtitle_font->LegacySize);
        const ImVec2 subtitle_size = ImGui::CalcTextSize("CS2 EXTERNAL");
        const float subtitle_offset = (ImGui::GetContentRegionAvail().x - subtitle_size.x) * 0.5f;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (subtitle_offset > 0.0f ? subtitle_offset : 0.0f));
        ImGui::TextUnformatted("CS2 EXTERNAL");
        ImGui::SetWindowFontScale(1.0f);
        ImGui::PopFont();
    }
    ImGui::PopStyleColor();

    constexpr float profile_height = 56.0f;
    ImGui::Dummy(ImVec2(0.0f, 22.0f));
    const float navigation_height = std::max(
        ImGui::GetContentRegionAvail().y - profile_height - 14.0f, 80.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::BeginChild("SidebarNavigation",
        ImVec2(ImGui::GetContentRegionAvail().x + 18.0f, navigation_height), ImGuiChildFlags_None);

    const auto navigation_item = [&](const char* label, SidebarIcon icon, int page)
    {
        if (SidebarItem(label, icon, selected_item == page))
            selected_item = page;
        ImGui::Dummy(ImVec2(0.0f, 2.0f));
    };

    navigation_item("Home", SidebarIcon::Home, 0);
    navigation_item("Combat", SidebarIcon::Combat, 1);
    navigation_item("Visuals", SidebarIcon::Visuals, 2);
    navigation_item("Misc", SidebarIcon::Miscellaneous, 3);
    navigation_item("Configs", SidebarIcon::Configs, 4);
    navigation_item("Settings", SidebarIcon::Settings, 5);

    const ImVec2 navigation_position = ImGui::GetWindowPos();
    const ImVec2 navigation_size = ImGui::GetWindowSize();
    g_sidebar_scrollbar_visible = ImGui::GetScrollMaxY() > 0.0f;
    g_sidebar_scrollbar_rect = {
        static_cast<LONG>(navigation_position.x + navigation_size.x - 16.0f),
        static_cast<LONG>(navigation_position.y),
        static_cast<LONG>(navigation_position.x + navigation_size.x),
        static_cast<LONG>(navigation_position.y + navigation_size.y),
    };
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::Dummy(ImVec2(0.0f, 14.0f));

    const ImVec2 profile_start = ImGui::GetCursorScreenPos();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImVec2 avatar_center(profile_start.x + 20.0f, profile_start.y + 20.0f);
    draw_list->AddCircleFilled(avatar_center, 19.0f, IM_COL32(35, 35, 35, 255), 24);
    draw_list->AddCircle(avatar_center, 19.0f,
        ImGui::ColorConvertFloat4ToU32(g_normal_color), 24, 1.5f);
    DrawIcon(draw_list, SidebarIcon::User, avatar_center, 22.0f,
        ImGui::ColorConvertFloat4ToU32(g_icon_color));

    SYSTEMTIME local_time{};
    GetLocalTime(&local_time);
    char date[16]{};
    std::snprintf(
        date,
        sizeof(date),
        "%02u/%02u/%04u",
        static_cast<unsigned>(local_time.wDay),
        static_cast<unsigned>(local_time.wMonth),
        static_cast<unsigned>(local_time.wYear));

    draw_list->AddText(nullptr, 17.0f, ImVec2(profile_start.x + 48.0f, profile_start.y + 2.0f),
        ImGui::ColorConvertFloat4ToU32(g_normal_color), g_watermark_username.c_str());
    draw_list->AddText(nullptr, 15.0f, ImVec2(profile_start.x + 48.0f, profile_start.y + 25.0f),
        ImGui::ColorConvertFloat4ToU32(g_inactive_color), date);
    ImGui::Dummy(ImVec2(0.0f, 42.0f));

    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    ImGui::SameLine(0.0f, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(32.0f, 30.0f));
    for (bool& visible : g_child_scrollbar_visible)
        visible = false;
    ImGui::BeginChild("Content", ImVec2(0.0f, 0.0f), ImGuiChildFlags_AlwaysUseWindowPadding,
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    switch (selected_item)
    {
    case 0: DrawHomePage(); break;
    case 1: DrawCombatPage(); break;
    case 2: DrawVisualsPage(); break;
    case 3: DrawMiscPage(); break;
    case 4: DrawConfigsPage(); break;
    case 5: DrawSettingsPage(); break;
    }

    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    static bool dragging_menu = false;
    static ImVec2 menu_drag_offset{};
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const bool mouse_over_menu = ImGui::IsMouseHoveringRect(
        menu_position, ImVec2(menu_position.x + menu_size.x, menu_position.y + menu_size.y));
    const bool popup_open = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
    if (mouse_over_menu && !ImGui::IsAnyItemHovered() && !popup_open &&
        ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        dragging_menu = true;
        menu_drag_offset = ImVec2(mouse.x - menu_position.x, mouse.y - menu_position.y);
    }
    if (dragging_menu)
    {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            g_menu_position = ImVec2(
                mouse.x - menu_drag_offset.x,
                mouse.y - menu_drag_offset.y);
            g_menu_position.x = std::clamp(g_menu_position.x,
                viewport->WorkPos.x,
                viewport->WorkPos.x + std::max(0.0f, viewport->WorkSize.x - menu_size.x));
            g_menu_position.y = std::clamp(g_menu_position.y,
                viewport->WorkPos.y,
                viewport->WorkPos.y + std::max(0.0f, viewport->WorkSize.y - menu_size.y));
        }
        else
        {
            dragging_menu = false;
        }
    }
    ImGui::End();
    ImGui::PopStyleVar();

    const bool is_esp_active = (selected_item == 2 && IsEspSubtabActive() && g_AppState.guiActive && g_Settings.esp.showPreview);
    DrawEspPreviewPopup(is_esp_active, menu_position, menu_size);

    DrawMouseGhost();
}

ApplyMenuTransition(menu_visibility);

ImGui::PopFont();
ImGui::GetStyle() = previous_style;
}
