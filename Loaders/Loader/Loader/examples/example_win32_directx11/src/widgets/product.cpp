//
// Created by n08i40k on 10.04.2024.
//

#include "product.h"

#include <map>
#include <imgui.h>
#include <iostream>
#include <windows.h>
#include <imgui_internal.h>

#include <random>


#include <animation_manager2.h>
#include "render/check_mark_rotated.h"
#include "text_with_description.h"

#include "hash_string.h"
#include "dynamic_size/dyn_im_vec2.h"
#include "fonts/icomoon_icons.h"
#include "fonts/lock_font.h"
#include <animation_manager2.h>
#include "../imgui/animation/impl/color.h"
#include "../imgui/animation/impl/linear.h"
#include "../imgui/animation/impl/linear_with_target.h"
#include "../imgui/animation/impl/cubic_bezier.h"
#include "../imgui/animation/impl/linear_with_target_2_d.h"
#include "../network/Helpers.h"


bool ImGui::Product(const char* label, ImTextureID texture_id, int status, const char* subscribe, const char* last_update, const char* last_launch, const char* status_text, bool has_subscription, ImTextureID gray_texture_id)
{
    ImGuiWindow* window = GetCurrentWindow();
    if (window->SkipItems)
        return false;

    ImGuiContext& g = *GImGui;
    const ImGuiStyle& style = g.Style;
    const ImGuiID id = window->GetID(label);

    ImVec2 pos = window->DC.CursorPos;

    const auto linear_hash = ani_gui::calculate_animation_hash("product_backgroud"_sh, id, window);
    if (!ani_gui::is_animation_exists(linear_hash)) {
        add_animation(
            linear_hash,
            std::make_unique<ani_gui::animations::cubic_bezier>(std::make_unique<ani_gui::animations::linear>(3.3f, false), ImVec4{0.68, -0.6, 0.32, 1.6}));
    }

    const ImRect total_bb(pos, pos + DynImVec2(398, 228));

    auto& linear_anim = ani_gui::get_animation<ani_gui::animations::cubic_bezier>(linear_hash);

    linear_anim.set_inverted(IsMouseHoveringRect(total_bb.Min, total_bb.Max) ? true : false);

    float bb_offset = (1.f - linear_anim.get_progress());

    ImVec2 size_offset((total_bb.GetSize() / 40) * bb_offset);

    ImRect bb(pos + size_offset, pos + DynImVec2(398, 228) - size_offset);

    const ImRect button_bb(bb.Max - ImVec2(55, 55), bb.Max - ImVec2(14, 14));
    ItemSize(total_bb.GetSize(), style.FramePadding.y);
    ItemAdd(total_bb, id);

    bool hovered, held;
    bool pressed = ButtonBehavior(total_bb, id, &hovered, &held, 0);

    float image_offset = 0.f;

    bool has_sub = has_subscription;
    if (subscribe && (strstr(subscribe, "expir") || strstr(subscribe, "none") || strstr(subscribe, "inactive") || strstr(subscribe, "Expiried"))) {
        has_sub = false;
    }

    ImTextureID active_tex = (has_sub || !gray_texture_id) ? texture_id : gray_texture_id;
    ImU32 img_tint = ImColor(1.f, 1.f, 1.f, 1.f);

    if (active_tex)
        window->DrawList->AddImageRounded(active_tex, bb.Min, bb.Max, ImVec2(0 + image_offset, 0 + image_offset), ImVec2(1 - image_offset, 1 - image_offset ), img_tint, style.FrameRounding);

    if (!has_sub) {
        // Overlay suave quando não há subscrição ativa
        window->DrawList->AddRectFilled(bb.Min, bb.Max, ImColor(16, 16, 20, int(90 * style.Alpha)), style.FrameRounding);
    }
    window->DrawList->AddRectFilled(bb.Min - ImVec2(1,1), bb.Max + ImVec2(1,1), ImColor(28, 28, 31, int((180 * style.Alpha) * linear_anim.get_progress())), style.FrameRounding);

    // Título do jogo (linha 20)
    PushFont(ImguiDynamicSize::medium_fonts[5]);
    window->DrawList->AddText(bb.Min + ImVec2(20, 20), ImColor(1.f, 1.f, 1.f, linear_anim.get_progress()), label);
    PopFont();

    // Determinar cores do status
    ImU32 shadow_col, circle_fill_col, circle_border_col, text_col;
    if (status == 1) { // UPDATING - Âmbar / Laranja
        shadow_col = ImColor(255, 185, 60, int((155 * style.Alpha) * linear_anim.get_progress()));
        circle_fill_col = ImColor(255, 185, 60, int((115 * style.Alpha) * linear_anim.get_progress()));
        circle_border_col = ImColor(255, 185, 60, int((255 * style.Alpha) * linear_anim.get_progress()));
        text_col = ImColor(255, 185, 60, int((235 * style.Alpha) * linear_anim.get_progress()));
    } else if (status == 2) { // DETECTED - Vermelho
        shadow_col = ImColor(255, 135, 135, int((125 * style.Alpha) * linear_anim.get_progress()));
        circle_fill_col = ImColor(255, 135, 135, int((125 * style.Alpha) * linear_anim.get_progress()));
        circle_border_col = ImColor(255, 135, 135, int((255 * style.Alpha) * linear_anim.get_progress()));
        text_col = ImColor(255, 135, 135, int((235 * style.Alpha) * linear_anim.get_progress()));
    } else { // UNDETECTED - Verde
        shadow_col = ImColor(135, 255, 169, int((155 * style.Alpha) * linear_anim.get_progress()));
        circle_fill_col = ImColor(135, 255, 169, int((105 * style.Alpha) * linear_anim.get_progress()));
        circle_border_col = ImColor(135, 255, 169, int((255 * style.Alpha) * linear_anim.get_progress()));
        text_col = ImColor(135, 255, 169, int((235 * style.Alpha) * linear_anim.get_progress()));
    }

    // Status (círculo com glow + texto) exatamente na linha 43 onde ficava "Subscription"
    const char* display_status = status_text;
    if (!display_status || display_status[0] == '\0') {
        if (status == 1) display_status = "Updating";
        else if (status == 2) display_status = "Detected";
        else display_status = "Undetected";
    }

    PushFont(ImguiDynamicSize::medium_fonts[3]);
    float status_font_h = ImguiDynamicSize::medium_fonts[3]->FontSize;
    float status_y = DynImVec2(0, 44.0f).y;
    ImVec2 dot_center = ImVec2(bb.Min.x + DynImVec2(26.0f, 0).x, bb.Min.y + status_y + status_font_h * 0.5f);

    window->DrawList->AddShadowCircle(dot_center, 4.5f, shadow_col, 25.f, ImVec2(0,0), 36);
    window->DrawList->AddCircleFilled(dot_center, 4.5f, circle_fill_col, 36);
    window->DrawList->AddCircle(dot_center, 4.5f, circle_border_col, 36, 1.8f);

    ImVec2 status_text_pos = ImVec2(dot_center.x + DynImVec2(10.0f, 0).x, bb.Min.y + status_y);
    window->DrawList->AddText(status_text_pos, text_col, display_status);
    float status_text_w = CalcTextSize(display_status).x;
    PopFont();

    if (!has_sub) {
        float scale = DynImVec2(1.0f, 0.0f).x;
        float lock_cx = status_text_pos.x + status_text_w + 18.0f * scale;
        float lock_cy = dot_center.y;
        ImGui::DrawPadlock(window->DrawList, ImVec2(lock_cx, lock_cy), scale, style.Alpha * linear_anim.get_progress());
    }

    PushStyleVar(ImGuiStyleVar_Alpha, linear_anim.get_progress());

    PushFont(ImguiDynamicSize::medium_fonts[3]);
    window->DrawList->AddText(bb.Min + DynImVec2(20, 174), GetColorU32(ImGuiCol_Text), "Last update");
    window->DrawList->AddText(bb.Min + DynImVec2(140, 174), GetColorU32(ImGuiCol_Text), "Author");
    PopFont();

    PushFont(ImguiDynamicSize::medium_fonts[4]);
    std::string formatted_update = FormatDateDDMMYYYY(last_update ? last_update : "");
    window->DrawList->AddText(bb.Min + DynImVec2(20, 190), ImColor(1.f, 1.f, 1.f, style.Alpha), formatted_update.c_str());
    window->DrawList->AddText(bb.Min + DynImVec2(140, 190), ImColor(1.f, 1.f, 1.f, style.Alpha), last_launch);
    PopFont();

    if (!has_sub) {
        window->DrawList->AddRectFilled(button_bb.Min, button_bb.Max, ImColor(35, 37, 45, int(220 * style.Alpha)), style.FrameRounding);
        PushFont(ImguiDynamicSize::semibold_fonts[3]);
        window->DrawList->AddText(button_bb.GetCenter() - CalcTextSize(ICON_PLAY_FILL_2) / 2, ImColor(120, 125, 135, int(210 * style.Alpha)), ICON_PLAY_FILL_2);
        PopFont();
    } else if (status == 1) {
        window->DrawList->AddRectFilledMultiColor(button_bb.Min, button_bb.Max,
            IM_COL32(217, 119, 6, int(210 * style.Alpha)), IM_COL32(180, 83, 9, int(210 * style.Alpha)),
            IM_COL32(180, 83, 9, int(210 * style.Alpha)), IM_COL32(217, 119, 6, int(210 * style.Alpha)), style.FrameRounding);
        PushFont(ImguiDynamicSize::semibold_fonts[3]);
        window->DrawList->AddText(button_bb.GetCenter() - CalcTextSize(ICON_PLAY_FILL_2) / 2, GetColorU32(ImGuiCol_TextDisabled), ICON_PLAY_FILL_2);
        PopFont();
    } else {
        window->DrawList->AddRectFilledMultiColor(button_bb.Min, button_bb.Max, GetColorU32(ImGuiCol_ButtonActive), GetColorU32(ImGuiCol_ButtonHovered), GetColorU32(ImGuiCol_ButtonHovered),  GetColorU32(ImGuiCol_ButtonActive), style.FrameRounding);
        PushFont(ImguiDynamicSize::semibold_fonts[3]);
        window->DrawList->AddText(button_bb.GetCenter() - CalcTextSize(ICON_PLAY_FILL_2) / 2, GetColorU32(ImGuiCol_TextDisabled), ICON_PLAY_FILL_2);
        PopFont();
    }

    PushClipRect(bb.Min, bb.Max, true);
    if (has_sub) {
        window->DrawList->AddShadowCircle(bb.GetCenter(), DynImVec2(15.f, 0).x, GetColorWithAlpha(status == 1 ? IM_COL32(217, 119, 6, 255) : GetColorU32(ImGuiCol_ButtonActive), style.Alpha / 5), 505.f, ImVec2(0,0));
    }
    PopClipRect();

    PopStyleVar();

    if (pressed && !has_sub) {
        return false;
    }

    return pressed;
}

bool ImGui::GradientBlock(const char* label, const char* value) {

    ImGuiWindow* window = GetCurrentWindow();
    if (window->SkipItems)
        return false;

    ImGuiContext& g = *GImGui;
    const ImGuiStyle& style = g.Style;
    const ImGuiID id = window->GetID(label);

    ImVec2 pos = window->DC.CursorPos;

    PushFont(ImguiDynamicSize::medium_fonts[4]);
    const ImRect total_bb(pos, pos + DynImVec2(CalcTextSize(label).x > CalcTextSize(value).x ? CalcTextSize(label).x : CalcTextSize(value).x, 35));

    ItemSize(total_bb.GetSize(), style.FramePadding.y);
    ItemAdd(total_bb, id);

    window->DrawList->AddText(ImVec2(total_bb.GetCenter().x - CalcTextSize(label).x / 2, pos.y), GetColorU32(ImGuiCol_Text), label);

    PopFont();

    PushFont(ImguiDynamicSize::bold_fonts[4]);
    const int vtx_idx_1 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
    window->DrawList->AddText(ImVec2(total_bb.GetCenter().x - CalcTextSize(value).x / 2, pos.y + 17.5f), GetColorU32(ImGuiCol_Text), value);
    const int vtx_idx_2 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(ImGui::GetWindowDrawList(), vtx_idx_1, vtx_idx_2, ImVec2(total_bb.GetCenter().x - CalcTextSize(value).x / 2, 17.5f), ImVec2(total_bb.GetCenter().x - CalcTextSize(value).x / 2, 17.5f) + ImGui::CalcTextSize(value), ImGui::GetColorU32(ImGuiCol_ButtonActive), ImGui::GetColorU32(ImGuiCol_ButtonHovered));
    PopFont();
}

LaunchProgressInfo g_LaunchProgress;

struct loading_state {
    bool fading;
    float x_pos, alpha;
    float total_alpha;
    float text_alpha;
    float radius_offset;
};


bool ImGui::LoadingButton(const char* label, const ImVec2& size_arg, INJECT_STATUSES status, ImGuiButtonFlags flags, bool disabled)
{
    ImGuiWindow* window = GetCurrentWindow();
    if (window->SkipItems)
        return false;

    ImGuiContext& g = *GImGui;
    const ImGuiStyle& style = g.Style;
    const ImGuiID id = window->GetID(label);
    const ImVec2 label_size = CalcTextSize(label, NULL, true);

    ImVec2 pos = window->DC.CursorPos;
    if ((flags & ImGuiButtonFlags_AlignTextBaseLine) && style.FramePadding.y < window->DC.CurrLineTextBaseOffset) // Try to vertically align buttons that are smaller/have no padding so that text baseline matches (bit hacky, since it shouldn't be a flag)
        pos.y += window->DC.CurrLineTextBaseOffset - style.FramePadding.y;
    ImVec2 size = CalcItemSize(size_arg, label_size.x + style.FramePadding.x * 2.0f, label_size.y + style.FramePadding.y * 2.0f);

    const ImRect bb(pos, pos + size);
    ItemSize(size, style.FramePadding.y);
    if (!ItemAdd(bb, id))
        return false;

    if (disabled) {
        ImGui::GetWindowDrawList()->AddRectFilled(bb.Min, bb.Max, IM_COL32(24, 25, 30, int(230 * style.Alpha)), style.FrameRounding);
        ImGui::GetWindowDrawList()->AddRect(bb.Min, bb.Max, IM_COL32(217, 119, 6, int(130 * style.Alpha)), style.FrameRounding, 0, 1.0f);

        window->DrawList->AddText(bb.GetCenter() - CalcTextSize(label) / 2, IM_COL32(245, 158, 11, int(220 * style.Alpha)), label);

        bool hovered_dis, held_dis;
        ButtonBehavior(bb, id, &hovered_dis, &held_dis, 0);
        return false;
    }

    bool hovered, held;
    bool pressed = ButtonBehavior(bb, id, &hovered, &held, flags);

    if (status == INJECTION || status == SUCCES) {
        hovered = false;
        held = false;
        pressed = false;
    }

    const auto linear_hash = ani_gui::calculate_animation_hash("button_delta"_sh, id, window);
    if (!ani_gui::is_animation_exists(linear_hash)) { add_animation( linear_hash, std::make_unique<ani_gui::animations::cubic_bezier>(std::make_unique<ani_gui::animations::linear>(3.7f, false), ImVec4{0.65, 0, 0.35, 1}));
    }

    const float shadow_radius = 40.f;

    static std::map<ImGuiID, loading_state> anim;
    auto it_anim = anim.find(id);

    if (it_anim == anim.end())
    {
        anim.insert({ id, loading_state() });
        it_anim = anim.find(id);
    }

    auto& linear_anim = ani_gui::get_animation<ani_gui::animations::cubic_bezier>(linear_hash);

    linear_anim.set_inverted(hovered || status != NONE  ? false : true);

    ImGui::GetWindowDrawList()->AddShadowRect(bb.Min, bb.Max, ImColor(0.f, 0.f, 0.f, style.Alpha / 2), 25.f, ImVec2(0,0), flags,style.FrameRounding );

    RenderNavHighlight(bb, id);
    const int vtx_idx_1 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
    ImGui::GetWindowDrawList()->AddRectFilled(bb.Min, bb.Max, ImColor(1.f, 1.f, 1.f, style.Alpha), style.FrameRounding, flags);

    PushClipRect(ImVec2(0, 0), ImVec2(3500, 3500), false);

    it_anim->second.x_pos = ImLinearSweep(it_anim->second.x_pos, it_anim->second.alpha > 0.5f ? bb.GetSize().x : 0.f, ImGui::GetIO().DeltaTime * 335.f);
    it_anim->second.alpha = ImLerp(it_anim->second.alpha,  it_anim->second.fading ? 0.f : it_anim->second.total_alpha , ImGui::GetIO().DeltaTime * 7.f);

    it_anim->second.total_alpha = ImLerp(it_anim->second.total_alpha, status == INJECTION ? 1.f : 0.f, ImGui::GetIO().DeltaTime * 10.f);
    it_anim->second.text_alpha = ImLerp(it_anim->second.text_alpha, status == SUCCES || status == FAILED  ? 1.f : 0.f, ImGui::GetIO().DeltaTime * 10.f);

    if(it_anim->second.x_pos >= bb.GetSize().x - shadow_radius - 25.f) {
        it_anim->second.fading = true;
    }

    if(it_anim->second.alpha < 0.01f && it_anim->second.fading) {
        it_anim->second.x_pos = 0.f + shadow_radius;
        it_anim->second.fading = false;
    }

    ImGui::GetWindowDrawList()->AddShadowRect(bb.Min, bb.Max, ImColor(1.f, 1.f, 1.f, linear_anim.get_progress()), 165.f * linear_anim.get_progress(), ImVec2(0,0), flags,style.FrameRounding );

    ImGui::GetWindowDrawList()->AddShadowCircle(ImVec2(bb.Min.x + it_anim->second.x_pos, bb.GetCenter().y),  5.f + ( shadow_radius * it_anim->second.alpha) , ImColor(1.f, 1.f, 1.f, it_anim->second.alpha), 250.f * it_anim->second.alpha, ImVec2(0, 0), 360);

    PopClipRect();

    const int vtx_idx_2 = ImGui::GetWindowDrawList()->VtxBuffer.Size;

    ImGui::ShadeVertsLinearColorGradientKeepAlpha(GetWindowDrawList(), vtx_idx_1, vtx_idx_2, bb.Min, bb.Max,
                                                  GetColorU32(ImGuiCol_ButtonActive),
                                                  GetColorU32(ImGuiCol_ButtonHovered));

    window->DrawList->AddText(bb.GetCenter() - CalcTextSize(label) / 2, GetColorWithAlpha(GetColorU32(ImGuiCol_TextDisabled), style.Alpha - (it_anim->second.text_alpha)), label);
    window->DrawList->AddText(bb.GetCenter() - CalcTextSize(label) / 2, GetColorWithAlpha(GetColorU32(ImGuiCol_TextDisabled), it_anim->second.text_alpha), status == SUCCES ? "Successful" : "Failed");

    return pressed;
}

void ImGui::RenderLaunchProgressBar(float bar_width, INJECT_STATUSES status)
{
    static float s_bar_alpha = 0.0f;
    static float s_smooth_prog = 0.0f;

    bool is_active = (status == INJECTION || status == SUCCES || status == FAILED);

    s_bar_alpha = ImLerp(s_bar_alpha, is_active ? 1.0f : 0.0f, ImClamp(ImGui::GetIO().DeltaTime * 9.0f, 0.02f, 1.0f));
    if (s_bar_alpha < 0.01f) {
        s_smooth_prog = 0.0f;
        return;
    }

    float target_p = (status == INJECTION) ? g_LaunchProgress.GetProgress() : (status == SUCCES ? 1.0f : 0.0f);
    s_smooth_prog = ImLerp(s_smooth_prog, target_p, ImClamp(ImGui::GetIO().DeltaTime * 7.0f, 0.02f, 1.0f));
    float prog = ImClamp(s_smooth_prog, 0.0f, 1.0f);

    float a = s_bar_alpha * ImGui::GetStyle().Alpha;

    ImGuiWindow* window = GetCurrentWindow();
    ImDrawList* dl = window->DrawList;
    ImVec2 pos = window->DC.CursorPos;

    float barH = 5.0f;
    float totalH = 26.0f;
    ImVec2 totalSize(bar_width, totalH);

    ItemSize(totalSize);
    if (!ItemAdd(ImRect(pos, pos + totalSize), window->GetID("##launch_prog_bar")))
        return;

    std::string stage = g_LaunchProgress.GetText();
    if (stage.empty()) stage = (status == SUCCES) ? "Ready!" : ((status == FAILED) ? "Failed" : "Launching...");
    int pct = (int)(prog * 100.0f + 0.5f);
    if (pct > 100) pct = 100;

    char pctBuf[16];
    snprintf(pctBuf, sizeof(pctBuf), "%d%%", pct);

    // Text row
    ImU32 textCol = (status == SUCCES) ? IM_COL32(52, 211, 153, int(245 * a)) :
                    ((status == FAILED) ? IM_COL32(248, 113, 113, int(245 * a)) :
                    IM_COL32(185, 195, 215, int(240 * a)));
    dl->AddText(pos, textCol, stage.c_str());

    ImVec2 pctSz = CalcTextSize(pctBuf);
    ImVec2 pctPos(pos.x + bar_width - pctSz.x, pos.y);
    ImU32 pctCol = (status == SUCCES) ? IM_COL32(52, 211, 153, int(255 * a)) :
                   ((status == FAILED) ? IM_COL32(248, 113, 113, int(255 * a)) :
                   IM_COL32(255, 140, 40, int(255 * a)));
    dl->AddText(pctPos, pctCol, pctBuf);

    // Progress bar track
    float barY = pos.y + 18.0f;
    ImVec2 trackMin(pos.x, barY);
    ImVec2 trackMax(pos.x + bar_width, barY + barH);

    // Dark track background
    dl->AddRectFilled(trackMin, trackMax, IM_COL32(10, 12, 18, int(220 * a)), 2.5f);
    dl->AddRect(trackMin, trackMax, IM_COL32(255, 255, 255, int(22 * a)), 2.5f, 0, 1.0f);

    float curW = bar_width * prog;
    if (curW > 1.0f) {
        ImVec2 activeMin(pos.x, barY);
        ImVec2 activeMax(pos.x + curW, barY + barH);

        if (status == SUCCES) {
            dl->AddShadowRect(activeMin, activeMax, IM_COL32(52, 211, 153, int(170 * a)), 10.0f, ImVec2(0, 0), 0, 2.5f);
            dl->AddRectFilled(activeMin, activeMax, IM_COL32(52, 211, 153, int(255 * a)), 2.5f);
        } else if (status == FAILED) {
            dl->AddShadowRect(activeMin, activeMax, IM_COL32(248, 113, 113, int(170 * a)), 10.0f, ImVec2(0, 0), 0, 2.5f);
            dl->AddRectFilled(activeMin, activeMax, IM_COL32(248, 113, 113, int(255 * a)), 2.5f);
        } else {
            dl->AddShadowRect(activeMin, activeMax, IM_COL32(255, 140, 40, int(160 * a)), 10.0f, ImVec2(0, 0), 0, 2.5f);
            dl->AddRectFilledMultiColor(activeMin, activeMax,
                IM_COL32(255, 140, 40, int(255 * a)), IM_COL32(200, 50, 80, int(255 * a)),
                IM_COL32(200, 50, 80, int(255 * a)), IM_COL32(255, 140, 40, int(255 * a)));
            dl->AddCircleFilled(ImVec2(pos.x + curW, barY + barH * 0.5f), 3.0f, IM_COL32(255, 255, 255, int(245 * a)), 12);
        }
    }
}

bool ImGui::MainImage(const char* label, ImTextureID texture_id, float next_delta) {
    ImGuiWindow* window = GetCurrentWindow();
    if (window->SkipItems)
        return false;

    ImGuiContext& g = *GImGui;
    const ImGuiStyle& style = g.Style;
    const ImGuiID id = window->GetID(label);

    ImVec2 pos = window->DC.CursorPos;

    const ImRect total_bb(pos, pos + DynImVec2(355, 195));

    ItemSize(total_bb.GetSize(), style.FramePadding.y);
    ItemAdd(total_bb, id);

    bool hovered, held;
    bool pressed = ButtonBehavior(total_bb, id, &hovered, &held, 0);

    if (texture_id)
        window->DrawList->AddImageRounded(texture_id, total_bb.Min, total_bb.Max, ImVec2(0, 0), ImVec2(1, 1), ImColor(1.f, 1.f, 1.f, 1.f), style.FrameRounding);

    PushFont(ImguiDynamicSize::bold_fonts[4]);
    const int vtx_idx_1 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
    window->DrawList->AddRect(total_bb.Min, total_bb.Max, ImColor(1.f, 1.f, 1.f, 1.f), style.FrameRounding);
    const int vtx_idx_2 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(ImGui::GetWindowDrawList(), vtx_idx_1, vtx_idx_2,total_bb.Min, total_bb.Max, ImGui::GetColorU32(ImGuiCol_ButtonActive), ImGui::GetColorU32(ImGuiCol_ButtonHovered));
    PopFont();

    return pressed;
}

bool ImGui::MiniImage(const char* label, ImTextureID texture_id,  int *v, int number) {
    ImGuiWindow* window = GetCurrentWindow();
    if (window->SkipItems)
        return false;

    ImGuiContext& g = *GImGui;
    const ImGuiStyle& style = g.Style;
    const ImGuiID id = window->GetID(label);

    ImVec2 pos = window->DC.CursorPos;

    const ImRect total_bb(pos, pos + DynImVec2(170, 95));

    ItemSize(total_bb.GetSize(), style.FramePadding.y);
    ItemAdd(total_bb, id);

    const auto linear_hash = ani_gui::calculate_animation_hash("miniimage_backgroud"_sh, id, window);
    if (!ani_gui::is_animation_exists(linear_hash)) {
        add_animation(
            linear_hash,
            std::make_unique<ani_gui::animations::cubic_bezier>(std::make_unique<ani_gui::animations::linear>(2.7f, false), ImVec4{0.68, -0.6, 0.32, 1.6}));
    }

    auto& linear_anim = ani_gui::get_animation<ani_gui::animations::cubic_bezier>(linear_hash);

    linear_anim.set_inverted(*v == number ? false : true);

    float image_offset = linear_anim.get_progress() / 8 + 0.05F;

    bool hovered, held;
    bool pressed = ButtonBehavior(total_bb, id, &hovered, &held, 0);

    if(pressed)
        *v = number;

    if (texture_id)
        window->DrawList->AddImageRounded(texture_id, total_bb.Min, total_bb.Max, ImVec2(0 + image_offset, 0 + image_offset ), ImVec2(1 - image_offset, 1 - image_offset), ImColor(1.f, 1.f, 1.f, 1.f), style.FrameRounding);

    window->DrawList->AddRectFilled(total_bb.Min, total_bb.Max, GetColorWithAlpha(GetColorU32(ImGuiCol_WindowBg),  linear_anim.get_progress() / 1.35), style.FrameRounding);

    PushFont(ImguiDynamicSize::medium_fonts[3]);
    ImRect text_bb(total_bb.GetCenter() - (CalcTextSize(ICON_CHECKS_LINE) / 2) * ImVec2(linear_anim.get_progress(), linear_anim.get_progress()) - ImVec2(6, 5), total_bb.GetCenter() - (CalcTextSize(ICON_CHECKS_LINE) / 2) + CalcTextSize(ICON_CHECKS_LINE) + ImVec2(6, 5));

    const int vtx_idx_1 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
    window->DrawList->AddText(ImguiDynamicSize::medium_fonts[3], ImguiDynamicSize::medium_fonts[3]->FontSize- (ImguiDynamicSize::medium_fonts[3]->FontSize - (ImguiDynamicSize::medium_fonts[3]->FontSize * linear_anim.get_progress())), total_bb.GetCenter() - (CalcTextSize(ICON_CHECKS_LINE) / 2) * ImVec2(linear_anim.get_progress(), linear_anim.get_progress()), ImColor(1.f, 1.f, 1.f, linear_anim.get_progress()), ICON_CHECKS_LINE);

    const int vtx_idx_2 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(ImGui::GetWindowDrawList(), vtx_idx_1, vtx_idx_2, text_bb.Min, text_bb.Max, ImGui::GetColorU32(ImGuiCol_ButtonActive), ImGui::GetColorU32(ImGuiCol_ButtonHovered));
    PopFont();

    return pressed;
}

void ImGui::DrawPadlock(ImDrawList* drawList, ImVec2 center, float scale, float alpha, ImU32 color)
{
    if (!drawList || alpha <= 0.01f) return;
    if (scale < 0.5f) scale = 1.0f;

    int a = int(245.0f * alpha);
    if (a > 255) a = 255;
    if (a <= 0) return;

    // Caixa compacta com cantos arredondados (20x20 px)
    float badge_w = 20.0f * scale;
    float badge_h = 20.0f * scale;
    float rounding = 4.5f * scale;

    float cx = floorf(center.x) + 0.5f;
    float cy = floorf(center.y) + 0.5f;

    ImVec2 badge_min = ImVec2(cx - badge_w * 0.5f, cy - badge_h * 0.5f);
    ImVec2 badge_max = ImVec2(cx + badge_w * 0.5f, cy + badge_h * 0.5f);

    // Sombra subtil da caixa (sem desvio para manter a centragem ótica vertical)
    drawList->AddRectFilled(badge_min + ImVec2(0, 0.5f * scale), badge_max + ImVec2(0, 0.5f * scale), IM_COL32(0, 0, 0, int(60.0f * alpha)), rounding);

    // Fundo cinzento sólido
    drawList->AddRectFilled(badge_min, badge_max, IM_COL32(38, 41, 50, int(230.0f * alpha)), rounding);

    // Borda cinzenta de contraste
    drawList->AddRect(badge_min, badge_max, IM_COL32(65, 70, 84, int(180.0f * alpha)), rounding, 0, 1.0f);

    // Ícone real (FontAwesome 6 Lock) rigorosamente centrado
    ImFont* icon_font = ImguiDynamicSize::medium_fonts[1] ? ImguiDynamicSize::medium_fonts[1] :
                        (ImguiDynamicSize::medium_fonts[0] ? ImguiDynamicSize::medium_fonts[0] : ImGui::GetFont());

    const ImFontGlyph* glyph = icon_font ? icon_font->FindGlyph(0xF023) : nullptr;
    ImVec2 icon_pos;
    if (glyph && glyph->Visible) {
        float glyph_center_x = (glyph->X0 + glyph->X1) * 0.5f;
        float glyph_center_y = (glyph->Y0 + glyph->Y1) * 0.5f;
        icon_pos = ImVec2(floorf(cx - glyph_center_x), floorf(cy - glyph_center_y));
    } else {
        PushFont(icon_font);
        ImVec2 sz = CalcTextSize(ICON_LOCK);
        PopFont();
        icon_pos = ImVec2(floorf(cx - sz.x * 0.5f), floorf(cy - sz.y * 0.5f));
    }

    ImU32 icon_col = (color & ~IM_COL32_A_MASK) | ((ImU32)a << IM_COL32_A_SHIFT);
    drawList->AddText(icon_font, icon_font->FontSize, icon_pos, icon_col, ICON_LOCK);
}

