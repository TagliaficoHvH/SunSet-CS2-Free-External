#include "page_helpers.h"
#include "../draw_helpers.h"

void CaptureScrollbar(int index)
{
    const ImVec2 child_position = ImGui::GetWindowPos();
    const ImVec2 child_size = ImGui::GetWindowSize();
    g_child_scrollbar_visible[index] = ImGui::GetScrollMaxY() > 0.0f;
    g_child_scrollbar_rects[index] = {
        static_cast<LONG>(child_position.x + child_size.x - 16.0f),
        static_cast<LONG>(child_position.y),
        static_cast<LONG>(child_position.x + child_size.x),
        static_cast<LONG>(child_position.y + child_size.y),
    };
}

void BeginCard(const char* id, const char* title, SidebarIcon icon, const ImVec2& size)
{
    ImVec2 card_size = size;
    if (card_size.y <= 0.0f)
        card_size.y = 220.0f;

    ImGui::BeginChild(id, card_size, ImGuiChildFlags_AlwaysUseWindowPadding,
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    const ImVec2 pos = ImGui::GetCursorScreenPos();
    DrawIcon(ImGui::GetWindowDrawList(), icon,
        ImVec2(pos.x + 7.0f, pos.y + 7.0f), 13.0f,
        ImGui::ColorConvertFloat4ToU32(g_icon_color));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 20.0f);
    ImGui::TextColored(g_normal_color, "%s", title);

    ImVec4 separator = g_line_color;
    separator.w *= 0.75f;
    ImGui::PushStyleColor(ImGuiCol_Separator, separator);
    ImGui::Separator();
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0.0f, 5.0f));

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::BeginChild("##scroll_body",
        ImVec2(ImGui::GetContentRegionAvail().x + 8.0f, 0.0f), ImGuiChildFlags_None);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
}

void EndCard(int scrollbar_index)
{
    CaptureScrollbar(scrollbar_index);
    ImGui::EndChild();
    ImGui::EndChild();
}
