#include "render.h"
#include <cmath>
#include "../../ImGui/imgui_internal.h"

ImU32 Color(RGB color)
{
    return IM_COL32(color.R, color.G, color.B, 255);
}

ImU32 Color(RGBs color)
{
    return IM_COL32(static_cast<int>(color.r * 255), static_cast<int>(color.g * 255), static_cast<int>(color.b * 255), 255);
}

namespace Render
{
    void DrawRect(int x, int y, int w, int h, RGBs color, int thickness)
    {
        ImGui::GetBackgroundDrawList()->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), Color(color), 0, 0, thickness);
    }

    void Line(float x1, float y1, float x2, float y2, RGBs color, float thickness)
    {
        ImGui::GetBackgroundDrawList()->AddLine(ImVec2(x1, y1), ImVec2(x2, y2), Color(color), thickness);
    }

    void Circle(float x, float y, float radius, RGBs color, float thickness)
    {
        ImGui::GetBackgroundDrawList()->AddCircle(ImVec2(x, y), radius, Color(color), 0, thickness);
    }

    void DrawTextA(float x, float y, const char* text, RGBs color)
    {
        ImGui::GetBackgroundDrawList()->AddText(ImVec2(x, y), Color(color), text);
    }
}