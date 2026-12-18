#pragma once

#include <algorithm>
#include <cstring>

#include "../../ImGui/imgui.h"

namespace OverlayDrag {
    // Drag a screen-space rectangle by its top-left (x, y).
    // Returns true while the widget is being dragged.
    inline bool Handle(const char* id, float& x, float& y, float w, float h, bool enabled) {
        if (!enabled || w <= 0.f || h <= 0.f) return false;

        ImGuiIO& io = ImGui::GetIO();
        const ImVec2 mouse = io.MousePos;
        const bool hovered = mouse.x >= x && mouse.x <= x + w && mouse.y >= y && mouse.y <= y + h;

        struct State {
            const char* activeId = nullptr;
            ImVec2      offset{};
        };
        static State s;

        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && hovered && !ImGui::IsAnyItemActive()) {
            s.activeId = id;
            s.offset = ImVec2(mouse.x - x, mouse.y - y);
        }

        if (s.activeId && std::strcmp(s.activeId, id) == 0) {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                x = mouse.x - s.offset.x;
                y = mouse.y - s.offset.y;
                x = (std::max)(0.f, (std::min)(x, io.DisplaySize.x - w));
                y = (std::max)(0.f, (std::min)(y, io.DisplaySize.y - h));
                return true;
            }
            s.activeId = nullptr;
        }

        return false;
    }
}
