#include "draw_helpers.h"
#include "app_context.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <dwmapi.h>
#include <cmath>
#include <algorithm>
#include <cstdio>

void ApplyRoundedWindowRegion(HWND window, int width, int height)
{
    const int corner_diameter = static_cast<int>(24.0f * g_ui_scale);
    HRGN region = CreateRoundRectRgn(0, 0, width + 1, height + 1, corner_diameter, corner_diameter);
    if (region != nullptr && SetWindowRgn(window, region, TRUE) == 0)
        DeleteObject(region);
}

void EnableSidebarBlur(HWND window)
{
    const BOOL use_dark_mode = TRUE;
    DwmSetWindowAttribute(
        window,
        DWMWA_USE_IMMERSIVE_DARK_MODE,
        &use_dark_mode,
        sizeof(use_dark_mode));

    RECT client{};
    GetClientRect(window, &client);
    const int sidebar_width = static_cast<int>(205.0f * g_ui_scale);
    const int menu_height = static_cast<int>(k_menu_height * g_ui_scale);
    const int menu_width = static_cast<int>(k_menu_width * g_ui_scale);
    const int menu_x = g_menu_position.x >= 0.0f
        ? static_cast<int>(g_menu_position.x)
        : (client.right - menu_width) / 2;
    const int menu_y = g_menu_position.y >= 0.0f
        ? static_cast<int>(g_menu_position.y)
        : (client.bottom - menu_height) / 2;
    const int corner_diameter = static_cast<int>(24.0f * g_ui_scale);
    const int corner_radius = corner_diameter / 2;
    HRGN blur_region = CreateRoundRectRgn(
        menu_x,
        menu_y,
        menu_x + sidebar_width,
        menu_y + menu_height,
        corner_diameter,
        corner_diameter);
    if (blur_region == nullptr)
        return;

    HRGN square_right_region = CreateRectRgn(
        menu_x + corner_radius,
        menu_y,
        menu_x + sidebar_width,
        menu_y + menu_height);
    if (square_right_region != nullptr)
    {
        CombineRgn(blur_region, blur_region, square_right_region, RGN_OR);
        DeleteObject(square_right_region);
    }

    DWM_BLURBEHIND blur{};
    blur.dwFlags = DWM_BB_ENABLE | DWM_BB_BLURREGION;
    blur.fEnable = TRUE;
    blur.hRgnBlur = blur_region;
    DwmEnableBlurBehindWindow(window, &blur);
    DeleteObject(blur_region);

    const MARGINS margins{ -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(window, &margins);
}

void EnableFullscreenBlur(HWND window, bool enable)
{
    if (!window) return;
    const BOOL use_dark_mode = TRUE;
    DwmSetWindowAttribute(
        window,
        DWMWA_USE_IMMERSIVE_DARK_MODE,
        &use_dark_mode,
        sizeof(use_dark_mode));

    DWM_BLURBEHIND blur{};
    blur.dwFlags = DWM_BB_ENABLE;
    blur.fEnable = enable ? TRUE : FALSE;
    DwmEnableBlurBehindWindow(window, &blur);

    if (enable)
    {
        const MARGINS margins{ -1, -1, -1, -1 };
        DwmExtendFrameIntoClientArea(window, &margins);
    }
}

void ApplyStyle(float scale)
{
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 12.0f;
    style.ChildRounding = 0.0f;
    style.FrameRounding = 6.0f;
    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 0.0f;
    style.ScrollbarSize = 8.0f;
    style.ScrollbarRounding = 8.0f;
    style.FontSizeBase = 16.0f;
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.090f, 0.090f, 0.090f, 1.0f);
    style.Colors[ImGuiCol_ChildBg] = ImVec4(0.090f, 0.090f, 0.090f, 1.0f);
    style.Colors[ImGuiCol_TitleBg] = ImVec4(0.070f, 0.070f, 0.070f, 1.0f);
    style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.070f, 0.070f, 0.070f, 1.0f);
    style.Colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.070f, 0.070f, 0.070f, 1.0f);
    style.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0.090f, 0.090f, 0.090f, 0.0f);
    style.Colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.230f, 0.230f, 0.230f, 0.85f);
    style.Colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.320f, 0.320f, 0.320f, 1.0f);
    style.Colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(1.000f, 0.550f, 0.150f, 1.0f);
    style.ScaleAllSizes(scale);
    style.FontScaleDpi = scale;
}

void DrawIcon(ImDrawList* draw_list, SidebarIcon icon, ImVec2 center, float size, ImU32 color)
{
    constexpr float pi = 3.14159265358979323846f;
    const float half = size * 0.5f;
    const float thickness = 1.7f;

    switch (icon)
    {
    case SidebarIcon::Home:
    {
        const ImVec2 roof[] = {
            ImVec2(center.x - half, center.y - 1.0f),
            ImVec2(center.x, center.y - half),
            ImVec2(center.x + half, center.y - 1.0f),
        };
        draw_list->AddPolyline(roof, IM_ARRAYSIZE(roof), color, ImDrawFlags_None, thickness);
        draw_list->AddRect(
            ImVec2(center.x - half + 2.0f, center.y - 1.0f),
            ImVec2(center.x + half - 2.0f, center.y + half),
            color, 1.5f, ImDrawFlags_None, thickness);
        break;
    }
    case SidebarIcon::Settings:
        draw_list->AddCircle(center, half - 1.0f, color, 16, thickness);
        draw_list->AddCircle(center, size * 0.18f, color, 12, thickness);
        for (int index = 0; index < 8; ++index)
        {
            const float angle = (pi * 2.0f * static_cast<float>(index)) / 8.0f;
            const ImVec2 direction(std::cos(angle), std::sin(angle));
            draw_list->AddLine(
                ImVec2(center.x + direction.x * half, center.y + direction.y * half),
                ImVec2(center.x + direction.x * (half + 2.5f), center.y + direction.y * (half + 2.5f)),
                color, thickness);
        }
        break;
    case SidebarIcon::User:
        draw_list->AddCircle(ImVec2(center.x, center.y - size * 0.20f), size * 0.20f, color, 16, thickness);
        draw_list->PathArcTo(
            ImVec2(center.x, center.y + size * 0.42f),
            size * 0.42f,
            pi + 0.30f,
            (pi * 2.0f) - 0.30f,
            16);
        draw_list->PathStroke(color, 0, thickness);
        break;
    case SidebarIcon::Combat:
    case SidebarIcon::Visuals:
    case SidebarIcon::Movement:
    case SidebarIcon::Players:
    case SidebarIcon::World:
    case SidebarIcon::Miscellaneous:
    case SidebarIcon::Configs:
    case SidebarIcon::Lua:
    case SidebarIcon::Bell:
    case SidebarIcon::Shield:
    case SidebarIcon::Star:
    case SidebarIcon::Bolt:
    {
        const char* glyph = "";
        switch (icon)
        {
        case SidebarIcon::Combat:        glyph = "\xef\x81\x9b"; break;
        case SidebarIcon::Visuals:       glyph = "\xef\x81\xae"; break;
        case SidebarIcon::Movement:      glyph = "\xef\x83\xa7"; break;
        case SidebarIcon::Players:       glyph = "\xef\x83\x80"; break;
        case SidebarIcon::World:         glyph = "\xef\x82\xac"; break;
        case SidebarIcon::Miscellaneous: glyph = "\xef\x87\x9e"; break;
        case SidebarIcon::Configs:       glyph = "\xef\x81\xbc"; break;
        case SidebarIcon::Lua:           glyph = "\xef\x84\xa1"; break;
        case SidebarIcon::Bell:          glyph = "\xef\x83\xb3"; break;
        case SidebarIcon::Shield:        glyph = "\xef\x84\xb2"; break;
        case SidebarIcon::Star:          glyph = "\xef\x81\x85"; break;
        case SidebarIcon::Bolt:          glyph = "\xef\x82\xa7"; break;
        default: break;
        }
        ImFont* font = ImGui::GetFont();
        const ImVec2 glyph_size = font->CalcTextSizeA(size, 1000.0f, 0.0f, glyph);
        draw_list->AddText(font, size,
            ImVec2(center.x - glyph_size.x * 0.5f, center.y - glyph_size.y * 0.5f),
            color, glyph);
        break;
    }
    }
}

void DrawAnimatedTitle(const char* text)
{
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const ImVec2 total_size = ImGui::CalcTextSize(text);
    const bool animations_enabled = !g_disable_animations;
    const float time = animations_enabled ? static_cast<float>(ImGui::GetTime()) : 0.0f;
    const float sweep = std::fmod(time * 52.0f, total_size.x + 64.0f) - 32.0f;
    const bool use_shimmer = animations_enabled && (g_title_effect == 1 || g_title_effect == 4 || g_title_effect == 6);
    const bool use_sparkles = animations_enabled && (g_title_effect == 2 || g_title_effect == 4 || g_title_effect == 5 || g_title_effect == 6);
    const bool use_glow = g_title_effect == 3 || g_title_effect == 5 || g_title_effect == 6;
    const int accent_red = static_cast<int>(g_title_effect_color.x * 255.0f);
    const int accent_green = static_cast<int>(g_title_effect_color.y * 255.0f);
    const int accent_blue = static_cast<int>(g_title_effect_color.z * 255.0f);
    const float effect_opacity = std::clamp(g_title_effect_color.w, 0.0f, 1.0f);

    const float centered_offset = (ImGui::GetContentRegionAvail().x - total_size.x) * 0.5f;
    const ImVec2 title_start(
        start.x + (centered_offset > 0.0f ? centered_offset : 0.0f),
        start.y);

    if (use_glow)
    {
        const float pulse = animations_enabled ? 0.82f + std::sin(time * 2.35f) * 0.18f : 1.0f;
        const float strength = g_title_glow_intensity;
        const float outer_radius = (4.2f + pulse * 0.8f) * strength;
        const float middle_radius = (2.4f + pulse * 0.5f) * strength;
        const int outer_alpha = static_cast<int>(std::min(32.0f * pulse * strength, 255.0f) * effect_opacity);
        const int middle_alpha = static_cast<int>(std::min(72.0f * pulse * strength, 255.0f) * effect_opacity);
        const int near_alpha = static_cast<int>(std::min(128.0f * pulse * strength, 255.0f) * effect_opacity);
        constexpr ImVec2 directions[] = {
            ImVec2(-1.0f, 0.0f), ImVec2(1.0f, 0.0f),
            ImVec2(0.0f, -1.0f), ImVec2(0.0f, 1.0f),
            ImVec2(-0.707f, -0.707f), ImVec2(0.707f, -0.707f),
            ImVec2(-0.707f, 0.707f), ImVec2(0.707f, 0.707f),
        };
        for (const ImVec2& direction : directions)
        {
            draw_list->AddText(
                ImVec2(
                    title_start.x + direction.x * outer_radius,
                    title_start.y + direction.y * outer_radius),
                IM_COL32(accent_red, accent_green, accent_blue, outer_alpha),
                text);
            draw_list->AddText(
                ImVec2(
                    title_start.x + direction.x * middle_radius,
                    title_start.y + direction.y * middle_radius),
                IM_COL32(accent_red, accent_green, accent_blue, middle_alpha),
                text);
            draw_list->AddText(
                ImVec2(
                    title_start.x + direction.x,
                    title_start.y + direction.y),
                IM_COL32(accent_red, accent_green, accent_blue, near_alpha),
                text);
        }
        draw_list->AddText(
            title_start,
            IM_COL32(accent_red, accent_green, accent_blue, static_cast<int>(105.0f * effect_opacity)),
            text);
    }

    if (use_sparkles)
    {
        constexpr int sparkle_count = 16;
        constexpr float pi = 3.14159265358979323846f;
        for (int index = 0; index < sparkle_count; ++index)
        {
            const float seed = static_cast<float>(index) * 17.371f;
            const float life = std::fmod(time * 0.54f + static_cast<float>(index) / sparkle_count, 1.0f);
            const float origin_x = title_start.x + std::fmod(seed * 3.17f, total_size.x);
            const float origin_y = title_start.y + total_size.y * (0.20f + std::fmod(seed, 10.0f) * 0.06f);
            const float direction_x = std::sin(seed * 1.91f);
            const float direction_y = std::cos(seed * 1.37f);
            const float travel = 3.0f + life * 15.0f;
            const ImVec2 center(
                origin_x + direction_x * travel,
                origin_y + direction_y * travel + life * life * 4.0f);
            const float fade = std::sin(life * pi);
            const float twinkle = 0.72f + 0.28f * std::sin(time * 8.0f + seed);
            const float intensity = fade * twinkle;
            const int glow_alpha = static_cast<int>(72.0f * intensity * effect_opacity);
            const int core_alpha = static_cast<int>(245.0f * intensity * effect_opacity);
            const float radius = 0.40f + 0.75f * intensity;

            draw_list->AddCircleFilled(
                center,
                radius * 3.2f,
                IM_COL32(accent_red, accent_green, accent_blue, glow_alpha),
                10);
            draw_list->AddCircleFilled(
                center,
                radius,
                IM_COL32(225 + accent_red / 9, 225 + accent_green / 9, 225 + accent_blue / 9, core_alpha),
                8);

            if ((index % 4) == 0 && intensity > 0.45f)
            {
                draw_list->AddLine(
                    ImVec2(center.x - direction_x * 4.0f, center.y - direction_y * 4.0f),
                    center,
                    IM_COL32(accent_red, accent_green, accent_blue, glow_alpha),
                    0.75f);
            }
        }
    }

    float cursor_x = title_start.x;

    for (const char* current = text; *current != '\0'; ++current)
    {
        const char glyph[2] = { *current, '\0' };
        const float glyph_width = ImGui::CalcTextSize(glyph).x;
        const float glyph_center = cursor_x - title_start.x + glyph_width * 0.5f;
        const float distance = std::fabs(glyph_center - sweep);
        const float highlight = use_shimmer && distance < 30.0f ? 1.0f - (distance / 30.0f) : 0.0f;
        const float wave = std::sin(time * 3.2f + glyph_center * 0.09f) * highlight * 1.3f;

        const int red = static_cast<int>(232.0f + (accent_red - 232.0f) * highlight);
        const int green = static_cast<int>(232.0f + (accent_green - 232.0f) * highlight);
        const int blue = static_cast<int>(232.0f + (accent_blue - 232.0f) * highlight);
        const int glow_alpha = static_cast<int>(70.0f * highlight * effect_opacity);
        const ImVec2 glyph_position(cursor_x, start.y - wave);

        if (glow_alpha > 0)
        {
            draw_list->AddText(
                ImVec2(glyph_position.x - 1.0f, glyph_position.y),
                IM_COL32(accent_red, accent_green, accent_blue, glow_alpha),
                glyph);
            draw_list->AddText(
                ImVec2(glyph_position.x + 1.0f, glyph_position.y),
                IM_COL32(accent_red, accent_green, accent_blue, glow_alpha),
                glyph);
        }

        draw_list->AddText(glyph_position,
            IM_COL32(red, green, blue, static_cast<int>(255.0f * effect_opacity)), glyph);
        cursor_x += glyph_width;
    }

    if (use_shimmer)
    {
        const float line_y = title_start.y + total_size.y + 4.0f;
        draw_list->AddLine(
            ImVec2(title_start.x, line_y),
            ImVec2(title_start.x + total_size.x, line_y),
            IM_COL32(accent_red, accent_green, accent_blue, static_cast<int>(35.0f * effect_opacity)),
            1.0f);

        const float segment_start = sweep - 14.0f;
        const float segment_end = sweep + 14.0f;
        const float clipped_start = segment_start < 0.0f ? 0.0f : segment_start;
        const float clipped_end = segment_end > total_size.x ? total_size.x : segment_end;
        if (clipped_end > clipped_start)
        {
            draw_list->AddLine(
                ImVec2(title_start.x + clipped_start, line_y),
                ImVec2(title_start.x + clipped_end, line_y),
                IM_COL32(accent_red, accent_green, accent_blue, static_cast<int>(220.0f * effect_opacity)),
                2.0f);
        }
    }

    ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, total_size.y + 7.0f));
}

void DrawSnowEffect(ImVec2 canvas_minimum, ImVec2 canvas_maximum, ImVec2 menu_minimum, ImVec2 menu_maximum)
{
    static float background_alpha = 0.0f;
    static float menu_alpha = 0.0f;
    const float delta_time = std::min(ImGui::GetIO().DeltaTime, 0.05f);
    const float background_target = g_menu_effects[0] ? 1.0f : 0.0f;
    const float menu_target = g_menu_effects[1] ? 1.0f : 0.0f;
    const float transition = std::min(delta_time * 5.0f, 1.0f);
    background_alpha += (background_target - background_alpha) * transition;
    menu_alpha += (menu_target - menu_alpha) * transition;

    if (g_disable_animations || (background_alpha < 0.002f && menu_alpha < 0.002f))
        return;

    const float width = canvas_maximum.x - canvas_minimum.x;
    const float height = canvas_maximum.y - canvas_minimum.y;
    if (width <= 0.0f || height <= 0.0f)
        return;

    ImDrawList* background_draw_list = ImGui::GetBackgroundDrawList();
    ImDrawList* menu_draw_list = ImGui::GetForegroundDrawList();
    const int particle_red = static_cast<int>(std::clamp(g_particle_color.x, 0.0f, 1.0f) * 255.0f);
    const int particle_green = static_cast<int>(std::clamp(g_particle_color.y, 0.0f, 1.0f) * 255.0f);
    const int particle_blue = static_cast<int>(std::clamp(g_particle_color.z, 0.0f, 1.0f) * 255.0f);
    const float particle_opacity = std::clamp(g_particle_color.w, 0.0f, 1.0f);
    const float time = static_cast<float>(ImGui::GetTime());
    constexpr float pi = 3.14159265358979323846f;
    const auto random_value = [](int seed)
    {
        const float value = std::sin(static_cast<float>(seed) * 12.9898f + 78.233f) * 43758.5453f;
        return value - std::floor(value);
    };

    background_draw_list->PushClipRect(canvas_minimum, canvas_maximum, true);
    menu_draw_list->PushClipRect(menu_minimum, menu_maximum, true);
    constexpr int snowflake_count = 58;
    for (int index = 0; index < snowflake_count; ++index)
    {
        const float initial_x = random_value(index * 7 + 3);
        const float initial_y = random_value(index * 11 + 5);
        const float speed = 16.0f + random_value(index * 13 + 7) * 20.0f;
        const float drift = 4.0f + random_value(index * 17 + 9) * 8.0f;
        const float phase = random_value(index * 19 + 11) * pi * 2.0f;
        const float travel_height = height + 24.0f;
        const float y = canvas_minimum.y - 12.0f + std::fmod(initial_y * travel_height + time * speed, travel_height);
        float x = canvas_minimum.x + initial_x * width + std::sin(time * 0.65f + phase) * drift;
        if (x < canvas_minimum.x)
            x += width;
        else if (x > canvas_maximum.x)
            x -= width;

        const bool over_menu = x >= menu_minimum.x && x <= menu_maximum.x &&
            y >= menu_minimum.y && y <= menu_maximum.y;
        const float layer_alpha = over_menu ? menu_alpha : background_alpha;
        if (layer_alpha < 0.002f)
            continue;

        ImDrawList* draw_list = over_menu ? menu_draw_list : background_draw_list;
        const float size = 1.5f + random_value(index * 23 + 13) * 1.8f;
        const float twinkle = 0.65f + 0.35f * std::sin(time * 1.8f + phase);
        const int alpha = static_cast<int>(100.0f * twinkle * layer_alpha * particle_opacity);
        const ImVec2 center(x, y);
        draw_list->AddCircleFilled(center, size * 1.8f,
            IM_COL32(particle_red, particle_green, particle_blue, alpha / 5), 10);
        for (int arm = 0; arm < 3; ++arm)
        {
            const float angle = phase * 0.08f + static_cast<float>(arm) * pi / 3.0f;
            const ImVec2 direction(std::cos(angle) * size, std::sin(angle) * size);
            draw_list->AddLine(
                ImVec2(center.x - direction.x, center.y - direction.y),
                ImVec2(center.x + direction.x, center.y + direction.y),
                IM_COL32(particle_red, particle_green, particle_blue, alpha), 0.9f);
        }
    }
    menu_draw_list->PopClipRect();
    background_draw_list->PopClipRect();
}

void DrawMouseGhost()
{
    struct TrailPoint
    {
        ImVec2 position{};
        float created_at = 0.0f;
        bool active = false;
    };

    static TrailPoint trail{};
    static ImVec2 last_sample{};
    static bool initialized = false;
    static float last_sample_time = 0.0f;

    if (!g_fatality_mouse_effect || g_disable_animations)
    {
        initialized = false;
        trail.active = false;
        return;
    }

    const ImVec2 mouse = ImGui::GetIO().MousePos;
    if (!ImGui::IsMousePosValid(&mouse))
    {
        initialized = false;
        return;
    }

    ImDrawList* draw_list = ImGui::GetForegroundDrawList();
    const int red = static_cast<int>(g_title_effect_color.x * 255.0f);
    const int green = static_cast<int>(g_title_effect_color.y * 255.0f);
    const int blue = static_cast<int>(g_title_effect_color.z * 255.0f);
    const float effect_opacity = std::clamp(g_title_effect_color.w, 0.0f, 1.0f);
    const float time = static_cast<float>(ImGui::GetTime());
    if (!initialized)
    {
        last_sample = mouse;
        last_sample_time = time;
        initialized = true;
    }

    const auto draw_cursor_shape = [draw_list](ImVec2 origin, float scale, ImU32 color, float thickness)
    {
        const ImVec2 points[] = {
            ImVec2(origin.x, origin.y),
            ImVec2(origin.x + 0.8f * scale, origin.y + 18.5f * scale),
            ImVec2(origin.x + 5.0f * scale, origin.y + 14.0f * scale),
            ImVec2(origin.x + 8.6f * scale, origin.y + 21.0f * scale),
            ImVec2(origin.x + 11.6f * scale, origin.y + 19.4f * scale),
            ImVec2(origin.x + 8.0f * scale, origin.y + 12.6f * scale),
            ImVec2(origin.x + 14.2f * scale, origin.y + 12.0f * scale),
        };
        draw_list->AddPolyline(points, IM_ARRAYSIZE(points), color, ImDrawFlags_Closed, thickness);
    };

    const float delta_x = mouse.x - last_sample.x;
    const float delta_y = mouse.y - last_sample.y;
    const float distance_squared = delta_x * delta_x + delta_y * delta_y;
    if (distance_squared >= 16.0f && time - last_sample_time >= 0.012f)
    {
        trail.position = last_sample;
        trail.created_at = time;
        trail.active = true;
        last_sample = mouse;
        last_sample_time = time;
    }

    constexpr float trail_lifetime = 0.19f;
    if (trail.active)
    {
        const float age = time - trail.created_at;
        if (age >= trail_lifetime)
        {
            trail.active = false;
        }
        else
        {
            const float remaining = 1.0f - age / trail_lifetime;
            const int alpha = static_cast<int>(155.0f * remaining * remaining * effect_opacity);
            const float scale = 0.58f + remaining * 0.16f;
            const ImVec2 position(trail.position.x + 2.5f, trail.position.y + 2.5f);

            draw_cursor_shape(position, scale, IM_COL32(red, green, blue, alpha / 4), 1.8f);
            draw_cursor_shape(position, scale, IM_COL32(red, green, blue, alpha), 0.65f);
        }
    }
}

bool SidebarItem(const char* label, SidebarIcon icon, bool selected)
{
    constexpr float item_height = 34.0f;
    constexpr float scrollbar_gap = 7.0f;
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const ImVec2 size(std::max(ImGui::GetContentRegionAvail().x - scrollbar_gap, 1.0f), item_height);

    ImGui::InvisibleButton(label, size);
    const bool hovered = ImGui::IsItemHovered();
    const bool clicked = ImGui::IsItemClicked();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();

    if (selected || hovered)
    {
        ImVec4 item_background = g_control_background_color;
        const float lift = selected ? 0.065f : 0.030f;
        item_background.x = std::min(item_background.x + lift, 1.0f);
        item_background.y = std::min(item_background.y + lift, 1.0f);
        item_background.z = std::min(item_background.z + lift, 1.0f);
        const ImU32 background = ImGui::ColorConvertFloat4ToU32(item_background);
        draw_list->AddRectFilled(start, ImVec2(start.x + size.x, start.y + size.y), background, 6.0f);
    }

    const ImU32 accent = ImGui::ColorConvertFloat4ToU32(g_menu_accent);
    const ImU32 foreground = ImGui::ColorConvertFloat4ToU32(
        selected ? g_normal_color : g_inactive_color);
    DrawIcon(draw_list, icon, ImVec2(start.x + 20.0f, start.y + item_height * 0.5f),
        15.0f, ImGui::ColorConvertFloat4ToU32(g_icon_color));

    const ImVec2 text_size = ImGui::CalcTextSize(label);
    draw_list->AddText(
        ImVec2(start.x + 42.0f, start.y + (item_height - text_size.y) * 0.5f),
        foreground,
        label);

    if (selected)
    {
        draw_list->AddRectFilled(
            ImVec2(start.x + size.x - 2.0f, start.y + 10.0f),
            ImVec2(start.x + size.x, start.y + size.y - 10.0f),
            accent,
            2.0f);
    }

    return clicked;
}

bool SidebarCollapseItem(const char* label, SidebarIcon icon, bool active, bool* expanded)
{
    constexpr float item_height = 34.0f;
    constexpr float scrollbar_gap = 7.0f;
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const ImVec2 size(std::max(ImGui::GetContentRegionAvail().x - scrollbar_gap, 1.0f), item_height);

    ImGui::InvisibleButton(label, size);
    const bool hovered = ImGui::IsItemHovered();
    const bool clicked = ImGui::IsItemClicked();
    if (clicked)
        *expanded = !*expanded;

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    if (active || hovered)
    {
        ImVec4 item_background = g_control_background_color;
        const float lift = active ? 0.040f : 0.030f;
        item_background.x = std::min(item_background.x + lift, 1.0f);
        item_background.y = std::min(item_background.y + lift, 1.0f);
        item_background.z = std::min(item_background.z + lift, 1.0f);
        draw_list->AddRectFilled(start, ImVec2(start.x + size.x, start.y + size.y),
            ImGui::ColorConvertFloat4ToU32(item_background), 6.0f);
    }

    const ImU32 accent = ImGui::ColorConvertFloat4ToU32(g_menu_accent);
    const ImU32 foreground = ImGui::ColorConvertFloat4ToU32(
        active ? g_normal_color : g_inactive_color);
    DrawIcon(draw_list, icon, ImVec2(start.x + 20.0f, start.y + item_height * 0.5f),
        15.0f, ImGui::ColorConvertFloat4ToU32(g_icon_color));
    const ImVec2 text_size = ImGui::CalcTextSize(label);
    draw_list->AddText(ImVec2(start.x + 42.0f, start.y + (item_height - text_size.y) * 0.5f),
        foreground, label);

    const ImVec2 arrow_center(start.x + size.x - 14.0f, start.y + item_height * 0.5f);
    if (*expanded)
    {
        draw_list->AddLine(ImVec2(arrow_center.x - 4.0f, arrow_center.y - 2.0f),
            ImVec2(arrow_center.x, arrow_center.y + 2.0f), foreground, 1.5f);
        draw_list->AddLine(ImVec2(arrow_center.x, arrow_center.y + 2.0f),
            ImVec2(arrow_center.x + 4.0f, arrow_center.y - 2.0f), foreground, 1.5f);
    }
    else
    {
        draw_list->AddLine(ImVec2(arrow_center.x - 2.0f, arrow_center.y - 4.0f),
            ImVec2(arrow_center.x + 2.0f, arrow_center.y), foreground, 1.5f);
        draw_list->AddLine(ImVec2(arrow_center.x + 2.0f, arrow_center.y),
            ImVec2(arrow_center.x - 2.0f, arrow_center.y + 4.0f), foreground, 1.5f);
    }

    return clicked;
}

namespace
{
constexpr float k_watermark_height = 34.0f;
float g_watermark_width = 0.0f;
ImVec2 g_watermark_position(-1.0f, -1.0f);
ImVec2 g_watermark_drag_offset{};
bool g_watermark_dragging = false;
bool g_watermark_anchored_right = true;

ImVec4 WatermarkAlpha(ImVec4 color, float alpha)
{
    color.w *= alpha;
    return color;
}
} // namespace

bool IsWatermarkHit(ImVec2 position)
{
    return g_watermark_position.x >= 0.0f &&
        position.x >= g_watermark_position.x &&
        position.y >= g_watermark_position.y &&
        position.x <= g_watermark_position.x + g_watermark_width &&
        position.y <= g_watermark_position.y + k_watermark_height;
}

void DrawWatermark()
{
    ImGuiIO& io = ImGui::GetIO();
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    constexpr float font_size = 12.0f;

    char fps[12]{};
    std::snprintf(fps, sizeof(fps), "%.0f", io.Framerate);
    SYSTEMTIME local_time{};
    GetLocalTime(&local_time);
    char time[16]{};
    std::snprintf(time, sizeof(time), "%02u:%02u:%02u",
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
    const float target_width = std::clamp(
        12.0f + text_width("SUNSET", 13.0f) + 22.0f +
        stat_width("FPS", fps) + stat_width("API", "DX11") + stat_width("", time) +
        12.0f + text_width(g_watermark_username.c_str(), font_size) + 12.0f,
        250.0f, viewport->WorkSize.x - 12.0f);
    if (g_watermark_width <= 0.0f)
        g_watermark_width = target_width;
    else
    {
        const float resize_speed = g_disable_animations
            ? 1.0f
            : 1.0f - std::exp(-io.DeltaTime * 12.0f);
        g_watermark_width += (target_width - g_watermark_width) * resize_speed;
    }

    if (g_watermark_position.x < 0.0f || g_watermark_position.y < 0.0f)
    {
        g_watermark_position = ImVec2(
            viewport->WorkPos.x + viewport->WorkSize.x - g_watermark_width - 18.0f,
            viewport->WorkPos.y + 18.0f);
    }
    else if (g_watermark_anchored_right)
    {
        g_watermark_position.x =
            viewport->WorkPos.x + viewport->WorkSize.x - g_watermark_width - 18.0f;
    }

    const bool hovered = IsWatermarkHit(io.MousePos);
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        g_watermark_dragging = true;
        g_watermark_anchored_right = false;
        g_watermark_drag_offset = ImVec2(
            io.MousePos.x - g_watermark_position.x,
            io.MousePos.y - g_watermark_position.y);
    }
    if (g_watermark_dragging)
    {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            g_watermark_position = ImVec2(
                io.MousePos.x - g_watermark_drag_offset.x,
                io.MousePos.y - g_watermark_drag_offset.y);
        }
        else
        {
            g_watermark_dragging = false;
        }
    }
    g_watermark_position.x = std::clamp(g_watermark_position.x,
        viewport->WorkPos.x,
        viewport->WorkPos.x + std::max(0.0f, viewport->WorkSize.x - g_watermark_width));
    g_watermark_position.y = std::clamp(g_watermark_position.y,
        viewport->WorkPos.y,
        viewport->WorkPos.y + std::max(0.0f, viewport->WorkSize.y - k_watermark_height));

    ImDrawList* draw_list = ImGui::GetForegroundDrawList();
    const ImVec2 minimum = g_watermark_position;
    const ImVec2 maximum(minimum.x + g_watermark_width, minimum.y + k_watermark_height);
    ImVec4 panel = g_popup_background_color;
    panel.w = std::max(panel.w * 0.94f, 0.82f);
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
    brand_color.x = std::min(1.0f, brand_color.x + 0.14f * pulse);
    brand_color.y = std::min(1.0f, brand_color.y + 0.14f * pulse);
    brand_color.z = std::min(1.0f, brand_color.z + 0.14f * pulse);

    const float middle_y = minimum.y + k_watermark_height * 0.5f;
    float x = minimum.x + 12.0f;
    draw_list->AddText(ImGui::GetFont(), 13.0f,
        ImVec2(x, middle_y - 6.5f),
        ImGui::ColorConvertFloat4ToU32(brand_color), "SUNSET");
    x += ImGui::GetFont()->CalcTextSizeA(13.0f, 1000.0f, 0.0f, "SUNSET").x + 11.0f;
    draw_list->AddLine(ImVec2(x, minimum.y + 6.0f),
        ImVec2(x, maximum.y - 6.0f),
        ImGui::ColorConvertFloat4ToU32(WatermarkAlpha(g_line_color, 0.90f)), 1.0f);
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
            x += ImGui::GetFont()->CalcTextSizeA(font_size, 1000.0f, 0.0f, label).x + 4.0f;
        }
        draw_list->AddText(ImGui::GetFont(), font_size, ImVec2(x, middle_y - 6.0f),
            ImGui::ColorConvertFloat4ToU32(g_normal_color), value);
        x += ImGui::GetFont()->CalcTextSizeA(font_size, 1000.0f, 0.0f, value).x + 12.0f;
    };

    const ImVec4 fps_color = io.Framerate >= 60.0f
        ? ImVec4(0.32f, 0.92f, 0.48f, 1.0f)
        : ImVec4(1.0f, 0.72f, 0.20f, 1.0f);
    draw_stat("FPS", fps, fps_color);
    draw_stat("API", "DX11", g_menu_accent);

    draw_stat("", time, ImVec4(1.0f, 0.62f, 0.20f, 1.0f));

    DrawIcon(draw_list, SidebarIcon::User, ImVec2(x + 4.0f, middle_y), 11.0f,
        ImGui::ColorConvertFloat4ToU32(g_icon_color));
    x += 12.0f;
    draw_list->AddText(ImGui::GetFont(), font_size, ImVec2(x, middle_y - 6.0f),
        ImGui::ColorConvertFloat4ToU32(g_normal_color), g_watermark_username.c_str());
}

void DrawLoadingButtonContents(ImDrawList* draw_list, ImVec2 minimum, ImVec2 maximum,
    const char* label, ImU32 color)
{
    if (draw_list == nullptr)
        return;

    constexpr float spinner_radius = 4.5f;
    constexpr float gap = 6.0f;
    const ImVec2 text_size = ImGui::CalcTextSize(label);
    const float total_width = text_size.x + gap + spinner_radius * 2.0f;
    const float start_x = minimum.x + (maximum.x - minimum.x - total_width) * 0.5f;
    const float text_y = minimum.y + (maximum.y - minimum.y - text_size.y) * 0.5f;
    draw_list->AddText(ImVec2(start_x, text_y), IM_COL32_WHITE, label);

    const ImVec2 center(
        start_x + text_size.x + gap + spinner_radius,
        minimum.y + (maximum.y - minimum.y) * 0.5f);
    const float angle = static_cast<float>(ImGui::GetTime()) * 7.5f;
    const ImU32 glow = (color & ~IM_COL32_A_MASK) | (55U << IM_COL32_A_SHIFT);
    draw_list->AddCircle(center, spinner_radius + 1.5f, glow, 18, 2.0f);
    draw_list->PathArcTo(center, spinner_radius, angle, angle + 4.55f, 18);
    draw_list->PathStroke(color, 0, 2.0f);
}
