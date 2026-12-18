#pragma once

#include "../app_context.h"
#include "../ui_widgets.h"
#include "../../cs/settings/Settings.h"
#include "../../cs/render/render.h"

inline ImVec4 ToImVec4(const RGBs& color, float alpha = 1.0f)
{
    return ImVec4(color.r, color.g, color.b, alpha);
}

inline void FromImVec4(const ImVec4& value, RGBs& color)
{
    color.r = value.x;
    color.g = value.y;
    color.b = value.z;
}

void BeginCard(const char* id, const char* title, SidebarIcon icon, const ImVec2& size = ImVec2(0.0f, 0.0f));
void EndCard(int scrollbar_index);
void CaptureScrollbar(int index);

inline void ColorPickerRGB(const char* label, RGBs& color, const ImVec4& accent)
{
    ImVec4 temp = ToImVec4(color, 1.0f);
    if (ui::ColorPicker(label, &temp, accent))
        FromImVec4(temp, color);
}

inline const char* const* ColorModes()
{
    static const char* modes[] = { "Static", "Rainbow", "Pulse" };
    return modes;
}

constexpr int ColorModeCount = 3;
