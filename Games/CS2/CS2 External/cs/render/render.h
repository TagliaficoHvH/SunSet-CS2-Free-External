#pragma once

#include "../../ImGui/imgui.h"
#include "../../ImGui/imgui_internal.h"

inline ImFont* WeaponIconFont = nullptr;

typedef struct
{
    ImU32 R;
    ImU32 G;
    ImU32 B;
} RGB;

struct RGBs {
    float r, g, b;
};

ImU32 Color(RGB color);
ImU32 Color(RGBs color);

namespace Render
{
    void DrawRect(int x, int y, int w, int h, RGBs color, int thickness);
    void Line(float x1, float y1, float x2, float y2, RGBs color, float thickness);
    void Circle(float x, float y, float radius, RGBs color, float thickness = 1.0f);
    void DrawTextA(float x, float y, const char* text, RGBs color);
    inline void DrawTextIcon(float x, float y, const char* icon, RGBs color, float fontSize = 20.0f) {
        if (!WeaponIconFont) return;

        ImDrawList* drawList = ImGui::GetBackgroundDrawList();
        ImVec2 textSize = WeaponIconFont->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, icon);

        // Centrar el icono
        ImVec2 pos = ImVec2(x - textSize.x / 2.0f, y - textSize.y / 2.0f);

        // Dibujar con borde negro para mejor visibilidad
        drawList->AddText(WeaponIconFont, fontSize,
            ImVec2(pos.x + 1, pos.y + 1),
            IM_COL32(0, 0, 0, 255),
            icon);

        // Dibujar el icono con el color especificado
        drawList->AddText(WeaponIconFont, fontSize,
            pos,
            IM_COL32((int)(color.r * 255), (int)(color.g * 255), (int)(color.b * 255), 255),
            icon);
    }
}

namespace MenuChrome {
    // Premium dashboard shell (SunSet Roblox style)
    static void DrawMenuShell(ImDrawList* dl, ImVec2 wp, ImVec2 ws, float rounding, float menuAlpha) {
        const ImVec2 p1(wp.x, wp.y);
        const ImVec2 p2(wp.x + ws.x, wp.y + ws.y);
        const float shellR = ImClamp(ImMin(rounding, ImMin(ws.x, ws.y) * 0.5f - 1.f), 4.f, rounding);

        const int baseA = static_cast<int>(250 * menuAlpha);
        dl->AddRectFilled(p1, p2, IM_COL32(9, 12, 22, baseA), shellR);

        dl->AddRectFilledMultiColor(
            p1, p2,
            IM_COL32(12, 18, 34, static_cast<int>(18 * menuAlpha)),
            IM_COL32(9, 14, 26, static_cast<int>(12 * menuAlpha)),
            IM_COL32(7, 10, 20, static_cast<int>(22 * menuAlpha)),
            IM_COL32(10, 15, 28, static_cast<int>(16 * menuAlpha)));

        dl->AddRect(p1, p2,
            IM_COL32(40, 55, 90, static_cast<int>(40 * menuAlpha)),
            shellR, 0, 1.0f);
    }
}