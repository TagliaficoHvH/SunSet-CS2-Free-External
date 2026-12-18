#include "Watermark.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <cmath>
#include <algorithm>
#include "../../../ImGui/imgui.h"
#include "../../../ImGui/imgui_internal.h"
#include "../../../cs/settings/Settings.h"
#include "../../../gui_v2/app_context.h"
#include "../../../gui_v2/draw_helpers.h"

namespace {

template <typename T>
static inline T Min(T a, T b) { return (a < b) ? a : b; }
template <typename T>
static inline T Max(T a, T b) { return (a > b) ? a : b; }
template <typename T>
static inline T Clamp(T v, T lo, T hi) { return (v < lo) ? lo : (v > hi) ? hi : v; }

constexpr float k_watermark_height = 34.0f;
static float    g_watermark_width = 0.0f;
static bool     g_watermark_dragging = false;
static ImVec2   g_watermark_drag_offset{};
static bool     g_watermark_anchored_right = false;

} // namespace

void RenderWatermark(int ping, int fps)
{
    if (!g_Settings.misc.watermark)
        return;

    ImGuiIO& io = ImGui::GetIO();
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    if (!viewport)
        return;

    constexpr float font_size = 12.0f;

    char fps_str[12]{};
    std::snprintf(fps_str, sizeof(fps_str), "%d", fps);

    char ping_str[12]{};
    std::snprintf(ping_str, sizeof(ping_str), "%d", ping);

    SYSTEMTIME local_time{};
    GetLocalTime(&local_time);
    char time_str[16]{};
    std::snprintf(time_str, sizeof(time_str), "%02u:%02u:%02u",
        static_cast<unsigned>(local_time.wHour),
        static_cast<unsigned>(local_time.wMinute),
        static_cast<unsigned>(local_time.wSecond));

    const auto text_width = [](const char* text, float size)
    {
        return ImGui::GetFont()->CalcTextSizeA(size, 1000.0f, 0.0f, text).x;
    };

    const auto stat_width = [&](const char* label, const char* value)
    {
        const float label_width = label[0] != '\0' ? text_width(label, font_size) + 4.0f : 0.0f;
        return 9.0f + label_width + text_width(value, font_size) + 12.0f;
    };

    const bool show_fps = g_Settings.misc.watermarkShowFPS;
    const bool show_ping = g_Settings.misc.watermarkShowPing;
    const bool show_time = g_Settings.misc.watermarkShowTime;
    const bool show_user = g_Settings.misc.watermarkShowUsername;

    float target_width = 12.0f + text_width("SUNSET", 13.0f) + 22.0f;
    if (show_fps)  target_width += stat_width("FPS", fps_str);
    if (show_ping) target_width += stat_width("MS", ping_str);
    if (show_time) target_width += stat_width("", time_str);
    if (show_user) target_width += 12.0f + text_width(g_watermark_username.c_str(), font_size) + 12.0f;

    target_width = Clamp(target_width,
        Min(250.0f, Max(1.0f, viewport->WorkSize.x - 12.0f)),
        Max(1.0f, viewport->WorkSize.x - 12.0f));

    if (g_watermark_width <= 0.0f)
        g_watermark_width = target_width;
    else
    {
        const float resize_speed = g_disable_animations
            ? 1.0f
            : 1.0f - std::exp(-io.DeltaTime * 12.0f);
        g_watermark_width += (target_width - g_watermark_width) * resize_speed;
    }

    if (g_Settings.watermarkPos.x < 0.0f || g_Settings.watermarkPos.y < 0.0f)
    {
        g_Settings.watermarkPos.x = viewport->WorkPos.x + viewport->WorkSize.x - g_watermark_width - 18.0f;
        g_Settings.watermarkPos.y = viewport->WorkPos.y + 18.0f;
        g_watermark_anchored_right = true;
    }
    else if (g_watermark_anchored_right)
    {
        g_Settings.watermarkPos.x = viewport->WorkPos.x + viewport->WorkSize.x - g_watermark_width - 18.0f;
    }

    ImVec2 position(g_Settings.watermarkPos.x, g_Settings.watermarkPos.y);

    const auto is_hit = [&](ImVec2 mouse)
    {
        return position.x >= 0.0f &&
            mouse.x >= position.x &&
            mouse.y >= position.y &&
            mouse.x <= position.x + g_watermark_width &&
            mouse.y <= position.y + k_watermark_height;
    };

    const bool hovered = is_hit(io.MousePos);
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        g_watermark_dragging = true;
        g_watermark_anchored_right = false;
        g_watermark_drag_offset = ImVec2(
            io.MousePos.x - position.x,
            io.MousePos.y - position.y);
    }
    if (g_watermark_dragging)
    {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            position = ImVec2(
                io.MousePos.x - g_watermark_drag_offset.x,
                io.MousePos.y - g_watermark_drag_offset.y);
            g_Settings.watermarkPos.x = position.x;
            g_Settings.watermarkPos.y = position.y;
        }
        else
        {
            g_watermark_dragging = false;
        }
    }

    position.x = Clamp(position.x,
        viewport->WorkPos.x,
        viewport->WorkPos.x + Max(0.0f, viewport->WorkSize.x - g_watermark_width));
    position.y = Clamp(position.y,
        viewport->WorkPos.y,
        viewport->WorkPos.y + Max(0.0f, viewport->WorkSize.y - k_watermark_height));

    g_Settings.watermarkPos.x = position.x;
    g_Settings.watermarkPos.y = position.y;

    ImDrawList* draw_list = ImGui::GetForegroundDrawList();
    const ImVec2 minimum = position;
    const ImVec2 maximum(minimum.x + g_watermark_width, minimum.y + k_watermark_height);

    ImVec4 panel = g_popup_background_color;
    panel.w = g_Settings.misc.watermarkTransparency;
    ImVec4 border = g_menu_accent;
    border.w *= hovered || g_watermark_dragging ? 0.64f : 0.38f;

    draw_list->AddRectFilled(minimum, maximum,
        ImGui::ColorConvertFloat4ToU32(panel), 7.0f);
    draw_list->AddRect(minimum, maximum,
        ImGui::ColorConvertFloat4ToU32(border), 7.0f, ImDrawFlags_None, 1.0f);

    const float pulse = g_disable_animations
        ? 0.0f
        : 0.5f + 0.5f * std::sin(static_cast<float>(ImGui::GetTime()) * 1.8f);
    ImVec4 brand_color = g_menu_accent;
    brand_color.x = Min(1.0f, brand_color.x + 0.14f * pulse);
    brand_color.y = Min(1.0f, brand_color.y + 0.14f * pulse);
    brand_color.z = Min(1.0f, brand_color.z + 0.14f * pulse);

    const float middle_y = minimum.y + k_watermark_height * 0.5f;
    float x = minimum.x + 12.0f;
    draw_list->AddText(ImGui::GetFont(), 13.0f,
        ImVec2(x, middle_y - 6.5f),
        ImGui::ColorConvertFloat4ToU32(brand_color), "SUNSET");
    x += text_width("SUNSET", 13.0f) + 11.0f;
    draw_list->AddLine(ImVec2(x, minimum.y + 6.0f),
        ImVec2(x, maximum.y - 6.0f),
        ImGui::ColorConvertFloat4ToU32(ImVec4(g_line_color.x, g_line_color.y, g_line_color.z, 0.90f)), 1.0f);
    x += 11.0f;

    const auto draw_stat = [&](const char* label, const char* value, ImVec4 dot_color)
    {
        draw_list->AddCircleFilled(ImVec2(x + 3.0f, middle_y), 3.0f,
            ImGui::ColorConvertFloat4ToU32(dot_color), 12);
        x += 9.0f;
        if (label[0] != '\0')
        {
            draw_list->AddText(ImGui::GetFont(), font_size, ImVec2(x, middle_y - 6.0f),
                ImGui::ColorConvertFloat4ToU32(g_inactive_color), label);
            x += text_width(label, font_size) + 4.0f;
        }
        draw_list->AddText(ImGui::GetFont(), font_size, ImVec2(x, middle_y - 6.0f),
            ImGui::ColorConvertFloat4ToU32(g_normal_color), value);
        x += text_width(value, font_size) + 12.0f;
    };

    if (show_fps)
    {
        const ImVec4 fps_color = fps >= 60
            ? ImVec4(0.32f, 0.92f, 0.48f, 1.0f)
            : ImVec4(1.0f, 0.72f, 0.20f, 1.0f);
        draw_stat("FPS", fps_str, fps_color);
    }
    if (show_ping)
    {
        const ImVec4 ping_color = ping <= 80
            ? ImVec4(0.32f, 0.92f, 0.48f, 1.0f)
            : ImVec4(1.0f, 0.72f, 0.20f, 1.0f);
        draw_stat("MS", ping_str, ping_color);
    }
    if (show_time)
    {
        draw_stat("", time_str, ImVec4(0.40f, 0.64f, 1.0f, 1.0f));
    }
    if (show_user)
    {
        DrawIcon(draw_list, SidebarIcon::User, ImVec2(x + 4.0f, middle_y), 11.0f,
            ImGui::ColorConvertFloat4ToU32(g_icon_color));
        x += 12.0f;
        draw_list->AddText(ImGui::GetFont(), font_size, ImVec2(x, middle_y - 6.0f),
            ImGui::ColorConvertFloat4ToU32(g_normal_color), g_watermark_username.c_str());
    }
}
