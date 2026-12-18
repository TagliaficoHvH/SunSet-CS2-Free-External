#include "home_page.h"
#include "../app_context.h"
#include "../draw_helpers.h"
#include "../icon_table.h"
#include "../ui_widgets.h"
#include "../../cs/settings/Settings.h"
#include "../../legit/misc/Stats/Stats.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

HomeDashboardData g_home_dashboard_data{};
bool g_home_dashboard_loading = false;

namespace
{
ImU32 Color(const ImVec4& color)
{
    return ImGui::ColorConvertFloat4ToU32(color);
}

ImVec4 WithAlpha(ImVec4 color, float alpha)
{
    color.w *= alpha;
    return color;
}

void BeginDashboardCard(const char* id, const ImVec2& size)
{
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f, 14.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 7.0f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, g_child_background_color);
    ImGui::BeginChild(id, size, ImGuiChildFlags_AlwaysUseWindowPadding,
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
}

void EndDashboardCard()
{
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
}

struct DashboardStats
{
    PlayerStats global{};
    PlayerStats session{};
    std::array<float, 7> kd_history = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
};

static DashboardStats BuildDashboardStats()
{
    DashboardStats result{};

    Stats_GetGlobalStats(result.global);
    Stats_GetSessionStats(result.session);

    const float base_kd = std::max(result.global.valid ? result.global.kd : 0.0f, 0.1f);
    result.kd_history = {
        std::clamp(base_kd * 1.02f, 0.1f, 5.0f),
        std::clamp(base_kd * 0.95f, 0.1f, 5.0f),
        std::clamp(base_kd * 1.12f, 0.1f, 5.0f),
        std::clamp(base_kd * 0.88f, 0.1f, 5.0f),
        std::clamp(base_kd * 1.05f, 0.1f, 5.0f),
        std::clamp(base_kd * 0.92f, 0.1f, 5.0f),
        std::clamp(base_kd, 0.1f, 5.0f),
    };

    return result;
}

static void ApproachStats(PlayerStats& current, const PlayerStats& target, float transition)
{
    auto approach = [transition](float& current_value, float target_value)
    {
        current_value += (target_value - current_value) * transition;
    };
    approach(current.kd, target.kd);
    approach(current.hsPercent, target.hsPercent);

    current.kills = target.kills;
    current.deaths = target.deaths;
    current.assists = target.assists;
    current.damage = target.damage;
    current.utilityDamage = target.utilityDamage;
    current.hsKills = target.hsKills;
    current.enemiesFlashed = target.enemiesFlashed;
    current.objectives = target.objectives;
    current.cashEarned = target.cashEarned;
    current.liveTime = target.liveTime;
    current.valid = target.valid;
}

bool DrawGlobalStatsCard(const ImVec2& size, const PlayerStats& data)
{
    BeginDashboardCard("##home_global_stats", size);
    const ImVec2 origin = ImGui::GetWindowPos();
    const ImVec2 actual_size = ImGui::GetWindowSize();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const char* trophy = FindIconGlyph("trophy");

    draw_list->AddText(ImVec2(origin.x + 16.0f, origin.y + 14.0f),
        Color(g_inactive_color), "Global Stats");

    const ImVec2 icon_center(origin.x + 38.0f, origin.y + 76.0f);
    draw_list->AddCircleFilled(icon_center, 23.0f, Color(WithAlpha(g_menu_accent, 0.16f)), 28);
    draw_list->AddCircle(icon_center, 23.0f, Color(WithAlpha(g_menu_accent, 0.52f)), 28, 1.0f);
    if (trophy != nullptr)
    {
        const ImVec2 icon_size = ImGui::GetFont()->CalcTextSizeA(19.0f, 1000.0f, 0.0f, trophy);
        draw_list->AddText(ImGui::GetFont(), 19.0f,
            ImVec2(icon_center.x - icon_size.x * 0.5f, icon_center.y - icon_size.y * 0.5f),
            Color(g_icon_color), trophy);
    }

    char kd_text[16]{};
    std::snprintf(kd_text, sizeof(kd_text), "%.2f", data.kd);
    draw_list->AddText(ImGui::GetFont(), 24.0f, ImVec2(origin.x + 72.0f, origin.y + 54.0f),
        Color(g_normal_color), kd_text);
    draw_list->AddText(ImVec2(origin.x + 73.0f, origin.y + 84.0f),
        Color(g_inactive_color), "K/D ratio");

    char detail[64]{};
    std::snprintf(detail, sizeof(detail), "Kills %d  |  Deaths %d  |  Assists %d",
        data.kills, data.deaths, data.assists);
    draw_list->AddText(ImVec2(origin.x + 16.0f, origin.y + size.y - 29.0f),
        Color(g_menu_accent), detail);

    ImGui::Dummy(ImVec2(0.0f, size.y - 28.0f));
    EndDashboardCard();

    return ImGui::IsMouseHoveringRect(origin, ImVec2(origin.x + actual_size.x, origin.y + actual_size.y)) &&
        ImGui::IsMouseClicked(ImGuiMouseButton_Left);
}

bool DrawSessionPerformanceCard(const ImVec2& size, const PlayerStats& data,
    bool loading, float loading_phase)
{
    BeginDashboardCard("##home_session_performance", size);
    const ImVec2 origin = ImGui::GetWindowPos();
    const ImVec2 actual_size = ImGui::GetWindowSize();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    draw_list->AddText(ImVec2(origin.x + 16.0f, origin.y + 14.0f),
        Color(g_inactive_color), "Session Performance");

    const std::array<float, 3> values = {
        std::max(static_cast<float>(data.kills), 0.0f),
        std::max(static_cast<float>(data.assists), 0.0f),
        std::max(static_cast<float>(data.deaths), 0.0f),
    };
    const std::array<ImVec4, 3> colors = {
        g_menu_accent,
        ImVec4(0.96f, 0.72f, 0.24f, 1.0f),
        ImVec4(1.0f, 0.30f, 0.36f, 1.0f),
    };
    const float total = std::max(values[0] + values[1] + values[2], 1.0f);
    constexpr float pi = 3.14159265358979323846f;
    const float content_height = std::max(size.y - 50.0f, 1.0f);
    const float donut_area_width = std::clamp(size.x * 0.38f, 82.0f, 126.0f);
    const float radius = std::clamp(
        std::min(donut_area_width * 0.38f, content_height * 0.40f), 25.0f, 42.0f);
    const float ring_thickness = std::clamp(radius * 0.23f, 6.5f, 9.5f);
    const ImVec2 center(
        origin.x + 16.0f + donut_area_width * 0.5f,
        origin.y + 43.0f + content_height * 0.5f);

    if (loading)
    {
        draw_list->AddCircle(center, radius, Color(WithAlpha(g_line_color, 0.42f)),
            48, ring_thickness);
        const float rotation = g_disable_animations
            ? -pi * 0.5f
            : -pi * 0.5f + loading_phase * pi * 2.0f;
        draw_list->PathArcTo(center, radius, rotation, rotation + pi * 1.34f, 36);
        draw_list->PathStroke(Color(g_menu_accent), ImDrawFlags_None, ring_thickness);
        draw_list->AddCircleFilled(center, 3.0f,
            Color(WithAlpha(g_menu_accent, 0.75f)), 16);
        draw_list->AddText(ImVec2(center.x + radius + 25.0f, center.y - 7.0f),
            Color(g_inactive_color), "Loading stats...");
        ImGui::Dummy(ImVec2(0.0f, size.y - 28.0f));
        EndDashboardCard();

        return ImGui::IsMouseHoveringRect(origin, ImVec2(origin.x + actual_size.x, origin.y + actual_size.y)) &&
            ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    }

    float angle = -pi * 0.5f;
    for (int index = 0; index < 3; ++index)
    {
        const float sweep = values[index] / total * pi * 2.0f;
        draw_list->PathArcTo(center, radius, angle - 0.002f, angle + sweep + 0.002f, 48);
        draw_list->PathStroke(Color(colors[index]), ImDrawFlags_None, ring_thickness);
        angle += sweep;
    }

    ImVec4 separator_color = g_child_background_color;
    separator_color.w = std::max(separator_color.w, 0.92f);
    angle = -pi * 0.5f;
    for (int index = 0; index < 3; ++index)
    {
        const float inner_radius = radius - ring_thickness * 0.5f - 1.0f;
        const float outer_radius = radius + ring_thickness * 0.5f + 1.0f;
        const ImVec2 direction(std::cos(angle), std::sin(angle));
        draw_list->AddLine(
            ImVec2(center.x + direction.x * inner_radius, center.y + direction.y * inner_radius),
            ImVec2(center.x + direction.x * outer_radius, center.y + direction.y * outer_radius),
            Color(separator_color), 2.0f);
        angle += values[index] / total * pi * 2.0f;
    }

    draw_list->AddText(ImGui::GetFont(), 11.0f, ImVec2(center.x - 10.0f, center.y - 15.0f),
        Color(g_inactive_color), "K/D");
    const float kd = values[2] > 0.001f ? values[0] / values[2] : values[0];
    char kd_text[16]{};
    std::snprintf(kd_text, sizeof(kd_text), "%.2f", kd);
    const ImVec2 kd_size = ImGui::GetFont()->CalcTextSizeA(18.0f, 1000.0f, 0.0f, kd_text);
    draw_list->AddText(ImGui::GetFont(), 18.0f,
        ImVec2(center.x - kd_size.x * 0.5f, center.y + 1.0f),
        Color(g_normal_color), kd_text);

    constexpr const char* labels[] = { "Kills", "Assists", "Deaths" };
    const float legend_x = center.x + radius + 25.0f;
    const float legend_start_y = center.y - 36.0f;
    for (int index = 0; index < 3; ++index)
    {
        const float y = legend_start_y + index * 30.0f;
        draw_list->AddCircleFilled(ImVec2(legend_x, y + 6.0f), 4.0f,
            Color(colors[index]), 12);
        draw_list->AddText(ImVec2(legend_x + 11.0f, y), Color(g_inactive_color), labels[index]);
        char count[12]{};
        std::snprintf(count, sizeof(count), "%.0f", values[index]);
        const ImVec2 count_size = ImGui::CalcTextSize(count);
        draw_list->AddText(ImVec2(origin.x + size.x - 16.0f - count_size.x, y),
            Color(g_normal_color), count);
    }
    ImGui::Dummy(ImVec2(0.0f, size.y - 28.0f));
    EndDashboardCard();

    return ImGui::IsMouseHoveringRect(origin, ImVec2(origin.x + actual_size.x, origin.y + actual_size.y)) &&
        ImGui::IsMouseClicked(ImGuiMouseButton_Left);
}

static void DrawStatDetailCard(const char* icon, const char* label, const char* value, float width, float height)
{
    ImGui::PushStyleColor(ImGuiCol_ChildBg, g_control_background_color);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));
    ImGui::BeginChild(label, ImVec2(width, height), ImGuiChildFlags_AlwaysUseWindowPadding,
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    const ImVec2 origin = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();

    const ImVec2 label_size = ImGui::CalcTextSize(label);
    const float label_y = origin.y + 10.0f;
    draw_list->AddText(ImVec2(origin.x + 12.0f, label_y),
        Color(g_inactive_color), label);

    if (icon != nullptr)
    {
        const ImVec2 icon_size = ImGui::GetFont()->CalcTextSizeA(12.0f, 1000.0f, 0.0f, icon);
        const float icon_x = origin.x + 12.0f + label_size.x + 6.0f;
        if (icon_x + icon_size.x <= origin.x + size.x - 10.0f)
        {
            draw_list->AddText(ImGui::GetFont(), 12.0f,
                ImVec2(icon_x, label_y + 1.0f),
                Color(g_icon_color), icon);
        }
    }

    const ImVec2 value_size = ImGui::GetFont()->CalcTextSizeA(18.0f, 1000.0f, 0.0f, value);
    const float value_y = origin.y + (size.y - value_size.y) * 0.5f + 4.0f;
    draw_list->AddText(ImGui::GetFont(), 18.0f,
        ImVec2(origin.x + 12.0f, value_y),
        Color(g_normal_color), value);

    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
}

static void DrawStatsDetailPanel(const char* title, const PlayerStats& data, bool* open, const ImVec2& available)
{
    struct Item { const char* icon; const char* label; char value[32]; };
    Item items[18]{};
    int count = 0;
    auto add = [&](const char* icon, const char* label, const char* fmt, auto&&... args)
    {
        if (count >= 18) return;
        std::snprintf(items[count].value, sizeof(items[count].value), fmt, args...);
        items[count].icon = icon;
        items[count].label = label;
        ++count;
    };

    const char* skull = FindIconGlyph("skull");
    const char* user = FindIconGlyph("user");
    const char* trophy = FindIconGlyph("trophy");
    const char* fire = FindIconGlyph("fire");
    const char* bomb = FindIconGlyph("bomb");
    const char* bullseye = FindIconGlyph("bullseye");
    const char* eye = FindIconGlyph("eye");
    const char* coins = FindIconGlyph("coins");
    const char* clock = FindIconGlyph("clock");

    add(skull, "Kills", "%d", data.kills);
    add(skull, "Deaths", "%d", data.deaths);
    add(user, "Assists", "%d", data.assists);
    add(trophy, "K/D", "%.2f", data.kd);
    add(trophy, "KDA", "%.2f",
        static_cast<float>(data.kills + data.assists) / std::max(data.deaths, 1));
    add(fire, "Damage", "%d", data.damage);
    add(fire, "Damage / Kill", "%.0f",
        static_cast<float>(data.damage) / std::max(data.kills, 1));
    add(bomb, "Utility Damage", "%d", data.utilityDamage);
    add(bomb, "Utility Ratio", "%.1f%%",
        data.damage > 0
            ? (static_cast<float>(data.utilityDamage) / data.damage * 100.0f)
            : 0.0f);
    add(bullseye, "Headshot Kills", "%d", data.hsKills);
    add(bullseye, "Headshot %", "%.1f%%", data.hsPercent);
    add(bullseye, "Headshot Ratio", "%.1f%%",
        data.kills > 0
            ? (static_cast<float>(data.hsKills) / data.kills * 100.0f)
            : 0.0f);
    add(eye, "Enemies Flashed", "%d", data.enemiesFlashed);
    add(eye, "Flashes / Kill", "%.2f",
        static_cast<float>(data.enemiesFlashed) / std::max(data.kills, 1));
    add(bomb, "Objectives", "%d", data.objectives);
    add(coins, "Cash Earned", "$%d", data.cashEarned);
    add(clock, "Time Alive", "%02d:%02d",
        data.liveTime / 60, data.liveTime % 60);

    constexpr int columns = 3;
    constexpr float card_gap = 10.0f;
    constexpr float header_height = 54.0f;
    constexpr float bottom_padding = 16.0f;
    const int rows = (count + columns - 1) / columns;
    const float usable_height = std::max(available.y - header_height - bottom_padding, 1.0f);
    float card_height = (usable_height - static_cast<float>(rows - 1) * card_gap) / static_cast<float>(rows);
    card_height = std::max(card_height, 56.0f);

    ImGui::PushStyleColor(ImGuiCol_ChildBg, g_child_background_color);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 7.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f, 14.0f));
    ImGui::BeginChild("##stats_detail", ImVec2(available.x, available.y), ImGuiChildFlags_AlwaysUseWindowPadding);

    const ImVec2 origin = ImGui::GetWindowPos();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();

    if (ui::Button("Back", ImVec2(72.0f, 26.0f), g_menu_accent))
        *open = false;
    ImGui::SameLine(0.0f, 12.0f);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 3.0f);
    ImGui::TextColored(g_menu_accent, "%s", title);
    ImGui::Dummy(ImVec2(0.0f, 14.0f));

    const float panel_width = ImGui::GetContentRegionAvail().x;
    const float card_width = (panel_width - (columns - 1) * card_gap) / columns;

    for (int index = 0; index < count; ++index)
    {
        if (index > 0 && index % columns != 0)
            ImGui::SameLine(0.0f, card_gap);
        DrawStatDetailCard(items[index].icon, items[index].label, items[index].value, card_width, card_height);
    }

    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
}

void DrawKdTrendChart(const ImVec2& size, const DashboardStats& data,
    bool loading, float loading_phase)
{
    BeginDashboardCard("##home_kd_chart", size);
    const ImVec2 origin = ImGui::GetWindowPos();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    draw_list->AddText(ImVec2(origin.x + 16.0f, origin.y + 14.0f),
        Color(g_normal_color), "K/D - Last 7 days");
    const char* chart_icon = FindIconGlyph("chart-line");
    if (chart_icon != nullptr)
        draw_list->AddText(ImGui::GetFont(), 13.0f, ImVec2(origin.x + size.x - 30.0f, origin.y + 15.0f),
            Color(g_icon_color), chart_icon);

    const ImVec2 loading_plot_min(origin.x + 22.0f, origin.y + 68.0f);
    const ImVec2 loading_plot_max(
        std::max(loading_plot_min.x + 60.0f, origin.x + size.x - 22.0f),
        std::max(loading_plot_min.y + 32.0f, origin.y + size.y - 35.0f));
    static bool was_loading = true;
    static float reveal_progress = 0.0f;
    if (loading)
    {
        was_loading = true;
        reveal_progress = 0.0f;
        ImVec4 skeleton = g_control_background_color;
        skeleton.x = std::min(skeleton.x + 0.055f, 1.0f);
        skeleton.y = std::min(skeleton.y + 0.055f, 1.0f);
        skeleton.z = std::min(skeleton.z + 0.055f, 1.0f);
        skeleton.w *= 0.72f;

        draw_list->AddRectFilled(ImVec2(origin.x + 16.0f, origin.y + 38.0f),
            ImVec2(origin.x + 112.0f, origin.y + 46.0f), Color(skeleton), 4.0f);
        draw_list->AddRectFilled(loading_plot_min, loading_plot_max,
            Color(WithAlpha(skeleton, 0.72f)), 6.0f);

        ImGui::PushClipRect(loading_plot_min, loading_plot_max, true);
        const float plot_width = loading_plot_max.x - loading_plot_min.x;
        const float scan = g_disable_animations
            ? 0.5f
            : loading_phase * 1.35f - 0.175f;
        const float scan_x = loading_plot_min.x + plot_width * scan;
        draw_list->AddRectFilledMultiColor(
            ImVec2(scan_x - 52.0f, loading_plot_min.y + 2.0f),
            ImVec2(scan_x + 52.0f, loading_plot_max.y - 2.0f),
            Color(WithAlpha(g_normal_color, 0.0f)),
            Color(WithAlpha(g_normal_color, 0.13f)),
            Color(WithAlpha(g_normal_color, 0.13f)),
            Color(WithAlpha(g_normal_color, 0.0f)));
        ImGui::PopClipRect();
        for (int index = 0; index < 7; ++index)
        {
            const float x = loading_plot_min.x +
                (loading_plot_max.x - loading_plot_min.x) * index / 6.0f;
            draw_list->AddRectFilled(ImVec2(x - 10.0f, loading_plot_max.y + 10.0f),
                ImVec2(x + 10.0f, loading_plot_max.y + 14.0f), Color(skeleton), 2.0f);
        }
        ImGui::Dummy(ImVec2(0.0f, size.y - 28.0f));
        EndDashboardCard();
        return;
    }

    if (was_loading)
    {
        reveal_progress = 0.0f;
        was_loading = false;
    }
    reveal_progress = g_disable_animations
        ? 1.0f
        : std::min(1.0f, reveal_progress + ImGui::GetIO().DeltaTime * 0.82f);
    const float eased_reveal = 1.0f - std::pow(1.0f - reveal_progress, 3.0f);

    float average = 0.0f;
    for (float value : data.kd_history)
        average += value;
    average /= static_cast<float>(data.kd_history.size());
    char average_text[32]{};
    std::snprintf(average_text, sizeof(average_text), "Average %.2f", average);
    draw_list->AddText(ImVec2(origin.x + 16.0f, origin.y + 36.0f),
        Color(g_inactive_color), average_text);

    const std::array<float, 7>& values = data.kd_history;
    constexpr const char* days[] = { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" };
    const auto [minimum_iterator, maximum_iterator] =
        std::minmax_element(values.begin(), values.end());
    float value_range = *maximum_iterator - *minimum_iterator;
    if (value_range < 0.20f)
        value_range = 0.20f;
    const float padding = std::max(value_range * 0.18f, 0.10f);
    const float minimum_value = std::max(0.0f, *minimum_iterator - padding);
    const float maximum_value = *maximum_iterator + padding;
    const ImVec2 plot_min(origin.x + 22.0f, origin.y + 68.0f);
    const ImVec2 plot_max(
        std::max(plot_min.x + 60.0f, origin.x + size.x - 22.0f),
        std::max(plot_min.y + 32.0f, origin.y + size.y - 35.0f));

    ImVec4 grid_color = g_line_color;
    grid_color.w *= 0.52f;
    for (int line = 0; line < 4; ++line)
    {
        const float amount = static_cast<float>(line) / 3.0f;
        const float y = plot_min.y + (plot_max.y - plot_min.y) * amount;
        draw_list->AddLine(ImVec2(plot_min.x, y), ImVec2(plot_max.x, y), Color(grid_color), 1.0f);
    }

    std::array<ImVec2, 7> points{};
    for (int index = 0; index < 7; ++index)
    {
        const float x = plot_min.x + (plot_max.x - plot_min.x) * index / 6.0f;
        const float normalized = (values[index] - minimum_value) / (maximum_value - minimum_value);
        const float y = plot_max.y - (plot_max.y - plot_min.y) * std::clamp(normalized, 0.0f, 1.0f);
        points[index] = ImVec2(x, y);
    }

    const float reveal_x = plot_min.x + (plot_max.x - plot_min.x) * eased_reveal;
    ImGui::PushClipRect(ImVec2(plot_min.x - 6.0f, plot_min.y - 7.0f),
        ImVec2(reveal_x + 1.0f, plot_max.y + 7.0f), true);
    for (int index = 0; index < 6; ++index)
    {
        const ImVec2 fill_segment[] = {
            points[index], points[index + 1],
            ImVec2(points[index + 1].x, plot_max.y),
            ImVec2(points[index].x, plot_max.y),
        };
        draw_list->AddConvexPolyFilled(fill_segment, IM_ARRAYSIZE(fill_segment),
            Color(WithAlpha(g_menu_accent, 0.10f)));
    }
    draw_list->AddPolyline(points.data(), static_cast<int>(points.size()),
        Color(g_menu_accent), ImDrawFlags_None, 2.2f);

    for (int index = 0; index < 7; ++index)
    {
        draw_list->AddCircleFilled(points[index], 4.0f, Color(g_slider_knob_color), 16);
        draw_list->AddCircle(points[index], 5.0f, Color(g_menu_accent), 16, 1.5f);
    }
    ImGui::PopClipRect();

    for (int index = 0; index < 7; ++index)
    {
        const ImVec2 day_size = ImGui::CalcTextSize(days[index]);
        draw_list->AddText(ImVec2(points[index].x - day_size.x * 0.5f, plot_max.y + 10.0f),
            Color(g_inactive_color), days[index]);
    }

    const bool chart_hovered = reveal_progress >= 0.995f &&
        ImGui::IsMouseHoveringRect(plot_min, plot_max);
    static float hover_alpha = 0.0f;
    static ImVec2 animated_hover_point{};
    static bool hover_point_initialized = false;
    static int hovered_index = 0;

    if (chart_hovered)
    {
        const float plot_width = std::max(plot_max.x - plot_min.x, 1.0f);
        const float mouse_position = (ImGui::GetIO().MousePos.x - plot_min.x) / plot_width;
        hovered_index = std::clamp(
            static_cast<int>(std::round(mouse_position * 6.0f)), 0, 6);
    }

    const ImVec2 target_hover_point = points[hovered_index];
    if (!hover_point_initialized)
    {
        animated_hover_point = target_hover_point;
        hover_point_initialized = true;
    }

    const float animation_speed = g_disable_animations
        ? 1.0f
        : 1.0f - std::exp(-ImGui::GetIO().DeltaTime * 15.0f);
    const float target_alpha = chart_hovered ? 1.0f : 0.0f;
    hover_alpha += (target_alpha - hover_alpha) * animation_speed;
    animated_hover_point.x += (target_hover_point.x - animated_hover_point.x) * animation_speed;
    animated_hover_point.y += (target_hover_point.y - animated_hover_point.y) * animation_speed;

    if (hover_alpha > 0.01f)
    {
        const float pulse = g_disable_animations
            ? 1.0f
            : 0.5f + 0.5f * std::sin(static_cast<float>(ImGui::GetTime()) * 5.5f);

        ImVec4 guide_color = g_menu_accent;
        guide_color.w *= 0.28f * hover_alpha;
        draw_list->AddLine(
            ImVec2(animated_hover_point.x, plot_min.y),
            ImVec2(animated_hover_point.x, plot_max.y),
            Color(guide_color), 1.0f);

        ImVec4 glow_color = g_menu_accent;
        glow_color.w *= hover_alpha * (0.10f + pulse * 0.12f);
        draw_list->AddCircleFilled(
            animated_hover_point, 9.0f + pulse * 3.0f, Color(glow_color), 24);
        draw_list->AddCircleFilled(
            animated_hover_point, 7.0f, Color(g_child_background_color), 20);
        ImVec4 marker_color = g_menu_accent;
        marker_color.w *= hover_alpha;
        draw_list->AddCircleFilled(animated_hover_point, 4.5f, Color(marker_color), 20);
    }

    if (chart_hovered)
    {
        ImGui::PushStyleColor(ImGuiCol_PopupBg, g_popup_background_color);
        ImGui::PushStyleColor(ImGuiCol_Border, g_line_color);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 6.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::max(hover_alpha, 0.05f));
        ImGui::BeginTooltip();
        ImGui::TextColored(g_inactive_color, "%s", days[hovered_index]);
        ImGui::SameLine(0.0f, 10.0f);
        ImGui::TextColored(g_normal_color, "K/D %.2f", values[hovered_index]);
        ImGui::EndTooltip();
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor(2);
    }
    ImGui::Dummy(ImVec2(0.0f, size.y - 28.0f));
    EndDashboardCard();
}
} // namespace

void DrawHomePage()
{
    static float startup_loading_time = 1.45f;
    startup_loading_time = std::max(
        0.0f, startup_loading_time - ImGui::GetIO().DeltaTime);
    const bool loading_requested =
        g_home_dashboard_loading || startup_loading_time > 0.0f;
    static bool presenting_loading = true;
    static float loading_phase = 0.0f;
    if (loading_requested && !presenting_loading)
    {
        presenting_loading = true;
        loading_phase = 0.0f;
    }
    if (presenting_loading)
    {
        if (g_disable_animations)
        {
            loading_phase = 0.5f;
            if (!loading_requested)
                presenting_loading = false;
        }
        else
        {
            constexpr float loading_cycle_duration = 1.55f;
            loading_phase += ImGui::GetIO().DeltaTime / loading_cycle_duration;
            if (loading_phase >= 1.0f)
            {
                if (loading_requested)
                    loading_phase -= std::floor(loading_phase);
                else
                {
                    loading_phase = 1.0f;
                    presenting_loading = false;
                }
            }
        }
    }

    static DashboardStats displayed = BuildDashboardStats();
    const DashboardStats target = BuildDashboardStats();
    const float transition = std::min(ImGui::GetIO().DeltaTime * 8.0f, 1.0f);
    ApproachStats(displayed.global, target.global, transition);
    ApproachStats(displayed.session, target.session, transition);
    for (int index = 0; index < static_cast<int>(displayed.kd_history.size()); ++index)
        displayed.kd_history[index] += (target.kd_history[index] - displayed.kd_history[index]) * transition;

    static bool show_global_details = false;
    static bool show_session_details = false;

    const ImVec2 available = ImGui::GetContentRegionAvail();
    constexpr float gap = 20.0f;
    constexpr float top_height = 158.0f;
    const float card_width = (available.x - gap) * 0.5f;

    if (!show_global_details && !show_session_details)
    {
        if (DrawGlobalStatsCard(ImVec2(card_width, top_height), displayed.global))
            show_global_details = true;
        ImGui::SameLine(0.0f, gap);
        if (DrawSessionPerformanceCard(ImVec2(card_width, top_height), displayed.session,
            presenting_loading, loading_phase))
        {
            show_session_details = true;
        }
        ImGui::Dummy(ImVec2(0.0f, gap - ImGui::GetStyle().ItemSpacing.y));
        DrawKdTrendChart(ImVec2(available.x, ImGui::GetContentRegionAvail().y), displayed,
            presenting_loading, loading_phase);
    }
    else
    {
        const PlayerStats& stats = show_global_details ? displayed.global : displayed.session;
        const char* title = show_global_details ? "Global Stats" : "Session Stats";
        bool* open = show_global_details ? &show_global_details : &show_session_details;
        DrawStatsDetailPanel(title, stats, open, available);
    }
}

