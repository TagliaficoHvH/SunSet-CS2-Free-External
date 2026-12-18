//
// Created by SystemX on 01.09.2024.
//

#ifndef DIAGRAM_H
#define DIAGRAM_H

#include <filesystem>

#include <animation_manager.h>
#include <animation_manager2.h>
#include "render/check_mark_rotated.h"
#include "text_with_description.h"
#include <vector>

#include "widgets/colored_text.h"
#include "hash_string.h"
#include "imgui/animation/animation_pack.h"
#include "imgui/animation/impl/cubic_bezier.h"
#include "imgui/animation/impl/linear_with_target.h"

namespace ImGui {
bool Diagram(const char* label, std::vector<std::string> horizontal, std::vector<int> vertical, int max, std::string end_text);
int DiagramLine(ImGuiPlotType plot_type, const char* label, float (*values_getter)(void* data, int idx), void* data, int values_count, int values_offset, std::vector<const char*> lower_block,  const char* overlay_text, float scale_min, float scale_max, const ImVec2& size_arg);

}

struct diagram_state {
    float y_size[6];
    float tooltip_alpha[6];
    float stoke_alpha[6];
    int hovering_block;
};

bool ImGui::Diagram(const char* label, std::vector<std::string> horizontal, std::vector<int> vertical, int max, std::string end_text)
{
    ImGuiWindow* window = GetCurrentWindow();
    if (window->SkipItems)
        return false;

    ImGuiContext& g = *GImGui;
    const ImGuiStyle& style = g.Style;
    const ImGuiID id = window->GetID(label);

    ImVec2 pos = window->DC.CursorPos;

    const ImRect bb(pos, pos + DynImVec2(355, 165));

    const ImRect button_bb(bb.Max - ImVec2(110, 45), bb.Max - ImVec2(15, 15));
    ItemSize(bb.GetSize(), style.FramePadding.y);
    ItemAdd(bb, id);

    ImRect block_bb[5];

    static std::map<ImGuiID, diagram_state> anim;
    auto it_anim = anim.find(id);

    if (it_anim == anim.end())
    {
        anim.insert({ id, diagram_state() });
        it_anim = anim.find(id);
    }

    window->DrawList->AddRectFilledMultiColor(bb.Min - ImVec2(1,1), bb.Max + ImVec2(1, 1), ImColor(0.094f, 0.094f, 0.094f, style.Alpha / 2), ImColor(0.094f, 0.094f, 0.094f, style.Alpha / 2),  ImColor(0.094f, 0.094f, 0.094f, style.Alpha), ImColor(0.094f, 0.094f, 0.094f, style.Alpha), style.FrameRounding);

    PushFont(ImguiDynamicSize::medium_fonts[2]);
    for(int i = 0; i < 5; i++) {
        float x_offset = 60 * i;

        if(style.Alpha >= 0.6f)
            it_anim->second.y_size[i] = ImLerp(it_anim->second.y_size[i], DynImVec2(120.f, 0).x * ((float)vertical[i] / (float)max), ImGui::GetIO().DeltaTime * 3.f);

        block_bb[i] = ImRect(ImVec2(bb.Min.x + DynImVec2(60.f, 0).x + x_offset, bb.Max.y - (DynImVec2(30.f, 0).x + it_anim->second.y_size[i])), ImVec2(bb.Min.x + DynImVec2(100.f, 0).x + x_offset, bb.Max.y - DynImVec2(30.f, 0).x ));

        window->DrawList->AddRectFilledMultiColor(block_bb[i].Min,
                                                  block_bb[i].Max,
                                                  GetColorU32(ImGuiCol_ButtonActive), GetColorU32(ImGuiCol_ButtonActive),
                                                  GetColorWithAlpha(GetColorU32(ImGuiCol_ButtonActive), 0.f),
                                                  GetColorWithAlpha(GetColorU32(ImGuiCol_ButtonActive), 0.f), style.FrameRounding / 2);

        window->DrawList->AddRect(block_bb[i].Min, block_bb[i].Max, ImColor(1.f, 1.f, 1.f, it_anim->second.stoke_alpha[i]), style.FrameRounding / 2, 0, 1.5f);

        window->DrawList->AddText(ImVec2(block_bb[i].GetCenter().x - CalcTextSize(horizontal[i].c_str()).x / 2, block_bb[i].Max.y + 5), GetColorU32(ImGuiCol_Text), horizontal[i].c_str());

        std::string block_text = std::to_string(vertical[i]) + end_text;

        //it_anim->second.tooltip_alpha[i] = ImLerp(it_anim->second.tooltip_alpha[i], block_bb[i].Contains(GetMousePos()) ? 1.f : 0.f, ImGui::GetIO().DeltaTime * 6.f);
        it_anim->second.stoke_alpha[i] = ImLerp(it_anim->second.stoke_alpha[i], block_bb[i].Contains(GetMousePos()) ? 0.2f : 0.f, ImGui::GetIO().DeltaTime * 6.f);
        it_anim->second.tooltip_alpha[i] = ImLerp(it_anim->second.tooltip_alpha[i], block_bb[i].Contains(GetMousePos()) && it_anim->second.hovering_block == i ? 1.f : 0.f, ImGui::GetIO().DeltaTime * 8.f);

        PushStyleVar(ImGuiStyleVar_WindowRounding, 3.f);
        PushStyleVar(ImGuiStyleVar_Alpha, it_anim->second.tooltip_alpha[i]);
        PushFont(ImguiDynamicSize::medium_fonts[4]);
        if(block_bb[i].Contains(GetMousePos())) {
            it_anim->second.hovering_block = i;
        }
        if(it_anim->second.tooltip_alpha[i] > 0.05f && it_anim->second.hovering_block == i) {
            ImGui::BeginTooltip();
            ImGui::GradientText(block_text.c_str());
            ImGui::EndTooltip();
        }
        PopStyleVar(2);
        PopFont();
    }

    ImVec2 center_value(bb.Min + DynImVec2(15, 65));

    window->DrawList->AddText(ImVec2(bb.Min.x + 15, center_value.y - 50), GetColorU32(ImGuiCol_Text), std::to_string(max).c_str());
    window->DrawList->AddText(ImVec2(bb.Min.x + 15, center_value.y), GetColorU32(ImGuiCol_Text), std::to_string(max / 2).c_str());
    window->DrawList->AddText(ImVec2(bb.Min.x + 15, center_value.y + 50), GetColorU32(ImGuiCol_Text), std::to_string(int(max * 0.10)).c_str());
    PopFont();

    bool hovered, held;
    bool pressed = ButtonBehavior(button_bb, id, &hovered, &held, 0);

    return pressed;
}

float MyValueGetter(void* data, int idx) {
    float* values = static_cast<float*>(data);
    return values[idx];
}

struct diagram_line_state {
    float cursor_pos_offset;
    float color_alpha;
    float different_alpha[99];

    int hovering_block;

    float tooltip_alpha[99];
    float stoke_alpha[99];

};

int ImGui::DiagramLine(ImGuiPlotType plot_type, const char* label, float (*values_getter)(void* data, int idx), void* data, int values_count, int values_offset, std::vector<const char*> lower_block, const char* overlay_text, float scale_min, float scale_max, const ImVec2& size_arg)
{
    ImGuiContext& g = *GImGui;
    ImGuiWindow* window = GetCurrentWindow();
    if (window->SkipItems)
        return -1;

    const ImGuiStyle& style = g.Style;
    const ImGuiID id = window->GetID(label);

    const ImVec2 label_size = CalcTextSize(label, NULL, true);
    const ImVec2 frame_size = CalcItemSize(size_arg, CalcItemWidth(), label_size.y + style.FramePadding.y * 2.0f);

    const ImRect frame_bb(window->DC.CursorPos, window->DC.CursorPos + frame_size);
    const ImRect inner_bb(frame_bb.Min, frame_bb.Max);
    const ImRect total_bb(frame_bb.Min, frame_bb.Max);
    ItemSize(total_bb.GetSize() + ImVec2(0, 20), style.FramePadding.y);
    if (!ItemAdd(total_bb, 0, &frame_bb))
        return -1;
    const bool hovered = ItemHoverable(frame_bb, id, g.LastItemData.InFlags);

    static std::map<ImGuiID, diagram_line_state> anim;
    auto it_anim = anim.find(id);

    if (it_anim == anim.end())
    {
        anim.insert({ id, diagram_line_state() });
        it_anim = anim.find(id);
    }

    // Determine scale from values if not specified
    if (scale_min == FLT_MAX || scale_max == FLT_MAX)
    {
        float v_min = FLT_MAX;
        float v_max = -FLT_MAX;
        for (int i = 0; i < values_count; i++)
        {
            const float v = values_getter(data, i);
            if (v != v) // Ignore NaN values
                continue;
            v_min = ImMin(v_min, v);
            v_max = ImMax(v_max, v);
        }
        if (scale_min == FLT_MAX)
            scale_min = v_min;
        if (scale_max == FLT_MAX)
            scale_max = v_max;
    }

    window->DrawList->AddRectFilledMultiColor(total_bb.Min - ImVec2(1,1), total_bb.Max + ImVec2(1, 1), ImColor(0.094f, 0.094f, 0.094f, style.Alpha / 2), ImColor(0.094f, 0.094f, 0.094f, style.Alpha / 2),  ImColor(0.094f, 0.094f, 0.094f, style.Alpha), ImColor(0.094f, 0.094f, 0.094f, style.Alpha), style.FrameRounding);

    ImGui::GetWindowDrawList()->AddShadowCircle(frame_bb.GetCenter(), 8.f, GetColorWithAlpha(ImGui::GetColorU32(ImGuiCol_ButtonActive), 0.5f - (1.f - ImGui::GetStyle().Alpha)), 300.f, ImVec2(0,0), 0, 360);


    it_anim->second.cursor_pos_offset = ImLerp(it_anim->second.cursor_pos_offset, ImGui::GetMousePos().x - frame_bb.Min.x, ImGui::GetIO().DeltaTime * (26.f));
    it_anim->second.color_alpha = ImLerp(it_anim->second.color_alpha, frame_bb.Contains(ImGui::GetMousePos()) ? 1.f : 0.f, ImGui::GetIO().DeltaTime * 16.f);

    if(it_anim->second.cursor_pos_offset < 0.f)
        it_anim->second.cursor_pos_offset = 0.f;

    const int values_count_min = (plot_type == ImGuiPlotType_Lines) ? 2 : 1;
    int idx_hovered = -1;
    if (values_count >= values_count_min)
    {
        int res_w = ImMin((int)frame_size.x, values_count) + ((plot_type == ImGuiPlotType_Lines) ? -1 : 0);
        int item_count = values_count + ((plot_type == ImGuiPlotType_Lines) ? -1 : 0);

        // Tooltip on hover
        if (hovered && inner_bb.Contains(g.IO.MousePos))
        {
            const float t = ImClamp((g.IO.MousePos.x - inner_bb.Min.x) / (inner_bb.Max.x - inner_bb.Min.x), 0.0f, 0.9999f);
            const int v_idx = (int)(t * item_count);
            IM_ASSERT(v_idx >= 0 && v_idx < values_count);

            const float v0 = values_getter(data, (v_idx + values_offset) % values_count);
            const float v1 = values_getter(data, (v_idx + 1 + values_offset) % values_count);



            idx_hovered = v_idx;
        }

        const float t_step = 1.0f / (float)res_w;
        const float inv_scale = (scale_min == scale_max) ? 0.0f : (1.0f / (scale_max - scale_min));

        float v0 = values_getter(data, (0 + values_offset) % values_count);
        float t0 = 0.0f;
        ImVec2 tp0 = ImVec2( t0, 1.0f - ImSaturate((v0 - scale_min) * inv_scale) );                       // Point in the normalized space of our target rectangle
        float histogram_zero_line_t = (scale_min * scale_max < 0.0f) ? (1 + scale_min * inv_scale) : (scale_min < 0.0f ? 0.0f : 1.0f);   // Where does the zero line stands

        const ImU32 col_base = GetColorU32((plot_type == ImGuiPlotType_Lines) ? ImGuiCol_PlotLines : ImGuiCol_PlotHistogram);
        const ImU32 col_hovered = GetColorU32((plot_type == ImGuiPlotType_Lines) ? ImGuiCol_PlotLinesHovered : ImGuiCol_PlotHistogramHovered);

        for (int n = 0; n < res_w; n++)
        {
            const float t = ImClamp((g.IO.MousePos.x - inner_bb.Min.x) / (inner_bb.Max.x - inner_bb.Min.x), 0.0f, 0.9999f);
            const int v_idx = (int)(t * item_count);

            const float t1 = t0 + t_step;
            const int v1_idx = (int)(t0 * item_count + 0.5f);
            IM_ASSERT(v1_idx >= 0 && v1_idx < values_count);
            const float v1 = values_getter(data, (v1_idx + values_offset + 1) % values_count);
            const ImVec2 tp1 = ImVec2( t1, 1.0f - ImSaturate((v1 - scale_min) * inv_scale) );

            // NB: Draw calls are merged together by the DrawList system. Still, we should render our batch are lower level to save a bit of CPU.
            ImVec2 pos0 = ImLerp(inner_bb.Min, inner_bb.Max, tp0);
            ImVec2 pos1 = ImLerp(inner_bb.Min, inner_bb.Max, tp1);


            it_anim->second.stoke_alpha[n] = ImLerp(it_anim->second.stoke_alpha[n], n == idx_hovered ? 0.2f : 0.f, ImGui::GetIO().DeltaTime * 6.f);
            it_anim->second.tooltip_alpha[n] = ImLerp(it_anim->second.tooltip_alpha[n], n == idx_hovered ? 1.f : 0.f, ImGui::GetIO().DeltaTime * 8.f);


            if(hovered && inner_bb.Contains(g.IO.MousePos)) {
                it_anim->second.hovering_block = n;
            }

            PushStyleVar(ImGuiStyleVar_WindowRounding, 3.f);
            PushStyleVar(ImGuiStyleVar_Alpha, it_anim->second.color_alpha);
            PushFont(ImguiDynamicSize::medium_fonts[4]);
            if( n == idx_hovered) {
                ImGui::BeginTooltip();

                std::string tooltip_msg = ICON_USER " " + std::to_string((int)v1);

                ImGui::TextColored(ImVec4(1.f, 1.f, 1.f, style.Alpha), tooltip_msg.c_str());
                ImGui::EndTooltip();
            }
            PopStyleVar(2);
            PopFont();

            window->DrawList->AddBezierCubic(pos0, pos0, pos1, pos1, GetColorU32(ImGuiCol_TextDescription), 2.f);

            PushClipRect(total_bb.Min, ImVec2(it_anim->second.cursor_pos_offset + frame_bb.Min.x, total_bb.Max.y), true);
            window->DrawList->AddBezierCubic(pos0, pos0, pos1, pos1, GetColorWithAlpha(GetColorU32(ImGuiCol_ButtonActive), it_anim->second.color_alpha / 2), 2.f);
            PopClipRect();

            float points_offset =  0.55f;

            ImVec2 points_poly[] = {
                pos0,
                ImVec2(pos0.x, frame_bb.Max.y),
                ImVec2(pos1.x, frame_bb.Max.y),
                pos1
            };

            ImRect block_rect(pos0, points_poly[2]);

            PushFont(ImguiDynamicSize::medium_fonts[1]);
            window->DrawList->AddText(ImVec2(block_rect.GetCenter().x - CalcTextSize(lower_block[n]).x / 2, frame_bb.Max.y + 5), GetColorU32(ImGuiCol_TextDescription), lower_block[n]);
            PopFont();


            PushClipRect(total_bb.Min, total_bb.Max, true);
            const int vtx_idx_1 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
            window->DrawList->AddConvexPolyFilled(points_poly, IM_ARRAYSIZE(points_poly), GetColorWithAlpha(col_base, 1.5f));
            const int vtx_idx_2 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
            ImGui::ShadeHorizLinearColorGradientSetAlpha(ImGui::GetWindowDrawList(), vtx_idx_1, vtx_idx_2, frame_bb.Min, total_bb.Max - ImVec2(0, 20), GetColorWithAlpha(GetColorU32(ImGuiCol_TextDescription), 0.4f), GetColorWithAlpha(GetColorU32(ImGuiCol_TextDescription), 0.0f) );
            PopClipRect();


            PushClipRect(total_bb.Min, ImVec2(it_anim->second.cursor_pos_offset + frame_bb.Min.x, total_bb.Max.y), true);
            const int vtx_idx_3 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
            window->DrawList->AddConvexPolyFilled(points_poly, IM_ARRAYSIZE(points_poly), GetColorWithAlpha(col_base, it_anim->second.color_alpha ));
            const int vtx_idx_4 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
            ImGui::ShadeHorizLinearColorGradientSetAlpha(ImGui::GetWindowDrawList(), vtx_idx_3, vtx_idx_4, total_bb.Min, total_bb.Max - ImVec2(0, 20), GetColorWithAlpha(GetColorU32(ImGuiCol_ButtonActive), it_anim->second.color_alpha / 3), GetColorWithAlpha(GetColorU32(ImGuiCol_ButtonActive), 0.0f) );
            PopClipRect();

            PushClipRect(ImVec2(it_anim->second.cursor_pos_offset + frame_bb.Min.x - 2.f, total_bb.Min.y), ImVec2(it_anim->second.cursor_pos_offset + frame_bb.Min.x, total_bb.Max.y), true);
            window->DrawList->AddConvexPolyFilled(points_poly, IM_ARRAYSIZE(points_poly), GetColorWithAlpha(GetColorU32(ImGuiCol_ButtonActive), it_anim->second.color_alpha / 3));
            PopClipRect();

            PushFont(ImguiDynamicSize::medium_fonts[3]);

            if(n == 0)
            window->DrawList->AddText(ImVec2(frame_bb.Min.x, inner_bb.Min.y) + style.ItemInnerSpacing + DynImVec2(0, 25), GetColorU32(ImGuiCol_TextDescription),
                             "Users increased by: ");


                it_anim->second.different_alpha[n] = ImLerp(it_anim->second.different_alpha[n], n == idx_hovered ? 1.f : 0.f, ImGui::GetIO().DeltaTime * 15.f);

            if(it_anim->second.different_alpha[n] > 0.005f) {
                const float v2 = values_getter(data, (n + values_offset) % values_count);
                const float v3 = values_getter(data, (n + 1 + values_offset) % values_count);

                std::string different_str = (int(v3 - v2) > 0 ? "+" : "") + std::to_string(int(v3 - v2)) + " ";

                float user_text_width = CalcTextSize("Users increased by:").x - 3;

                PushFont(ImguiDynamicSize::medium_fonts[6]);

                window->DrawList->AddText(
                    ImVec2(frame_bb.Min.x, inner_bb.Min.y) + style.ItemInnerSpacing + DynImVec2(user_text_width, 24),
                    (int(v3 - v2) > 0
                     ? ImColor(0.5f, 1.f, 0.5f, it_anim->second.different_alpha[n])
                     : ImColor(1.f, 0.5f, 0.5f, it_anim->second.different_alpha[n])),
                    (int(v3 - v2) > 0
                     ? ICON_UP_SMALL_FILL
                     : ICON_DOWN_SMALL_FILL));

                PopFont();

                PushFont(ImguiDynamicSize::regular_fonts[4]);
                window->DrawList->AddText(
                    ImVec2(frame_bb.Min.x, inner_bb.Min.y) + style.ItemInnerSpacing + DynImVec2(
                        user_text_width + CalcTextSize(ICON_UP_SMALL_FILL).x + 1, 23),
                    (int(v3 - v2) > 0 ?
                        ImColor(0.5f, 1.f, 0.5f, it_anim->second.different_alpha[n]) :
                        ImColor(1.f, 0.5f, 0.5f, it_anim->second.different_alpha[n])),
                    different_str.c_str());
                PopFont();
            }
            PopFont();

            t0 = t1;
            tp0 = tp1;
        }
    }

    PushFont(ImguiDynamicSize::medium_fonts[2]); PushClipRect(ImVec2(0, 0), ImVec2(3500, 3500), false);
    window->DrawList->AddText(ImVec2(frame_bb.Max.x + 6, total_bb.GetCenter().y - 45), GetColorU32(ImGuiCol_Text), std::to_string(int(scale_max)).c_str());
    window->DrawList->AddText(ImVec2(frame_bb.Max.x + 6, total_bb.GetCenter().y - 7), GetColorU32(ImGuiCol_Text), std::to_string(int(scale_max) / 2).c_str());
    window->DrawList->AddText(ImVec2(frame_bb.Max.x + 6, total_bb.GetCenter().y + 35), GetColorU32(ImGuiCol_Text), std::to_string(int(scale_max * 0.10)).c_str());
    PopFont(); PopClipRect();



    // Text overlay
    if (overlay_text)
        RenderTextClipped(ImVec2(frame_bb.Min.x, frame_bb.Min.y + style.FramePadding.y), frame_bb.Max, overlay_text, NULL, NULL, ImVec2(0.5f, 0.0f));

    PushFont(ImguiDynamicSize::bold_fonts[6]);
    const int vtx_idx_5 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
    RenderText(ImVec2(frame_bb.Min.x, inner_bb.Min.y) + style.ItemInnerSpacing, label);
    const int vtx_idx_6 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
    ImGui::ShadeVertsLinearColorGradientSetAlpha(ImGui::GetWindowDrawList(), vtx_idx_5, vtx_idx_6, frame_bb.Min + style.ItemInnerSpacing, frame_bb.Min + style.ItemInnerSpacing + CalcTextSize(label), GetColorU32(ImGuiCol_ButtonActive), GetColorU32(ImGuiCol_ButtonHovered) );
    PopFont();


    window->DrawList->AddRect(total_bb.Min, total_bb.Max, ImColor(1.f, 1.f, 1.f, 0.05f), style.FrameRounding);

    return idx_hovered;
}

#endif //DIAGRAM_H
