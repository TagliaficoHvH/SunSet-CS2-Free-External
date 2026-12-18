#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <vector>

enum class SidebarIcon
{
    Home,
    Settings,
    User,
    Combat,
    Visuals,
    Movement,
    Players,
    World,
    Miscellaneous,
    Configs,
    Lua,
    Bell,
    Shield,
    Star,
    Bolt,
};

struct ConfigEntry
{
    char name[64];
    char date[16];
    SidebarIcon icon = SidebarIcon::Configs;
    bool loaded = false;
};

struct LuaEntry
{
    char name[64];
    char date[16];
    char content[4096]{};
    SidebarIcon icon = SidebarIcon::Lua;
    bool loaded = false;
    FILETIME last_write_time = {};
};

constexpr float k_menu_width = 780.0f;
constexpr float k_menu_height = 550.0f;
constexpr float k_background_margin = 70.0f;
