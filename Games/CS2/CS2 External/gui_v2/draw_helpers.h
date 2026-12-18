#pragma once

#include "../ImGui/imgui.h"
#include "types.h"

void ApplyRoundedWindowRegion(HWND window, int width, int height);
void EnableSidebarBlur(HWND window);
void EnableFullscreenBlur(HWND window, bool enable);
void ApplyStyle(float scale);
void DrawIcon(ImDrawList* draw_list, SidebarIcon icon, ImVec2 center, float size, ImU32 color);
void DrawAnimatedTitle(const char* text);
void DrawSnowEffect(ImVec2 canvas_minimum, ImVec2 canvas_maximum, ImVec2 menu_minimum, ImVec2 menu_maximum);
void DrawMouseGhost();
void DrawWatermark();
bool IsWatermarkHit(ImVec2 position);
bool SidebarItem(const char* label, SidebarIcon icon, bool selected);
bool SidebarCollapseItem(const char* label, SidebarIcon icon, bool active, bool* expanded);
void DrawLoadingButtonContents(ImDrawList* draw_list, ImVec2 minimum, ImVec2 maximum,
    const char* label, ImU32 color);
