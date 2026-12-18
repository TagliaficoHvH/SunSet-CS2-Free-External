#pragma once

#include <array>

struct HomeDashboardData
{
    float wallet_balance = 1284.50f;
    float monthly_change = 12.4f;
    float kills = 128.0f;
    float assists = 42.0f;
    float deaths = 76.0f;
    std::array<float, 7> kd_history = { 1.12f, 1.34f, 1.08f, 1.56f, 1.41f, 1.72f, 1.64f };
};

extern HomeDashboardData g_home_dashboard_data;
// Set this while the future API request is in flight. The cards keep their
// layout and replace only the graph content with an animated loading state.
extern bool g_home_dashboard_loading;

void DrawHomePage();
