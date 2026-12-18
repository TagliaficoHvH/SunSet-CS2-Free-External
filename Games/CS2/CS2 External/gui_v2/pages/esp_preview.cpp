#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

#include "esp_preview.h"
#include "esp_preview_model.h"
#include "../app_context.h"
#include "../draw_helpers.h"
#include "../ui_widgets.h"
#include "../../cs/settings/Settings.h"
#include "../../cs/render/render.h"
#include "../../legit/esp/esp.h"
#include "../../cs/stb_image.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

namespace
{
    static ID3D11Device* s_previewDevice = nullptr;
    static ID3D11ShaderResourceView* s_modelTexture = nullptr;
    static int s_modelWidth = 0;
    static int s_modelHeight = 0;

    static void EnsureModelTextureLoaded()
    {
        if (s_modelTexture != nullptr)
            return;

        ID3D11Device* dev = s_previewDevice ? s_previewDevice : g_device;
        if (!dev)
            return;

        int channels = 0;
        unsigned char* rgba = stbi_load_from_memory(
            k_esp_preview_model_png,
            static_cast<int>(k_esp_preview_model_size),
            &s_modelWidth, &s_modelHeight, &channels, 4
        );

        if (!rgba)
            return;

        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = static_cast<UINT>(s_modelWidth);
        desc.Height = static_cast<UINT>(s_modelHeight);
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

        D3D11_SUBRESOURCE_DATA sub{};
        sub.pSysMem = rgba;
        sub.SysMemPitch = static_cast<UINT>(s_modelWidth * 4);

        ID3D11Texture2D* pTex = nullptr;
        if (SUCCEEDED(dev->CreateTexture2D(&desc, &sub, &pTex)) && pTex)
        {
            dev->CreateShaderResourceView(pTex, nullptr, &s_modelTexture);
            pTex->Release();
        }
        stbi_image_free(rgba);
    }
} // namespace

void EspPreview_Initialize(ID3D11Device* device)
{
    s_previewDevice = device;
    EnsureModelTextureLoaded();
}

void EspPreview_Shutdown()
{
    if (s_modelTexture)
    {
        s_modelTexture->Release();
        s_modelTexture = nullptr;
    }
    s_previewDevice = nullptr;
}

namespace
{
    struct EspSimulationState
    {
        int stance = 0;         // 0 = Standing, 1 = Crouching / Ducking
        int health = 85;        // 1 - 100 HP
        int distance = 24;      // 5 - 100 meters
        bool scoped = true;
        bool flashed = false;
        bool reloading = false;
        bool defusing = false;
        bool planting = false;
    };

    static EspSimulationState s_sim;

    inline ImU32 ToImU32(const RGBs& c, float a = 1.0f)
    {
        return IM_COL32(
            static_cast<int>(std::clamp(c.r, 0.0f, 1.0f) * 255.0f + 0.5f),
            static_cast<int>(std::clamp(c.g, 0.0f, 1.0f) * 255.0f + 0.5f),
            static_cast<int>(std::clamp(c.b, 0.0f, 1.0f) * 255.0f + 0.5f),
            static_cast<int>(std::clamp(a, 0.0f, 1.0f) * 255.0f + 0.5f)
        );
    }

    static bool DrawCompactSlider(const char* label, int* value, int minimum, int maximum,
        const char* suffix, const ImVec4& accent)
    {
        ImGui::PushID(label);
        const float avail = ImGui::GetContentRegionAvail().x;
        const float label_w = 56.0f;
        const float val_box_w = 34.0f;
        const float slider_w = avail - label_w - val_box_w - 8.0f;
        constexpr float row_h = 18.0f;
        constexpr float knob_radius = 5.0f;

        // Label on left
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(g_normal_color, "%s", label);

        ImGui::SameLine(label_w);
        const ImVec2 pos = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("##track", ImVec2(slider_w, row_h));
        const bool hovered = ImGui::IsItemHovered();
        const bool active = ImGui::IsItemActive();
        bool changed = false;

        if (active)
        {
            const float mouse_x = ImGui::GetIO().MousePos.x;
            const float t = std::clamp((mouse_x - pos.x - knob_radius) / (slider_w - knob_radius * 2.0f), 0.0f, 1.0f);
            const int new_val = minimum + static_cast<int>(std::round(t * (maximum - minimum)));
            if (new_val != *value)
            {
                *value = new_val;
                changed = true;
            }
        }

        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float track_y = pos.y + row_h * 0.5f;
        const float track_w = slider_w - knob_radius * 2.0f;
        const float t = std::clamp(static_cast<float>(*value - minimum) / static_cast<float>(maximum - minimum), 0.0f, 1.0f);
        const float knob_x = pos.x + knob_radius + track_w * t;

        // Track background
        dl->AddLine(ImVec2(pos.x + knob_radius, track_y), ImVec2(pos.x + slider_w - knob_radius, track_y),
            ImGui::ColorConvertFloat4ToU32(g_slider_background_color), 3.0f);

        // Active track fill
        if (t > 0.001f)
        {
            dl->AddLine(ImVec2(pos.x + knob_radius, track_y), ImVec2(knob_x, track_y),
                ImGui::ColorConvertFloat4ToU32(accent), 3.0f);
        }

        // Knob
        const ImVec4 knob_col = active ? accent : (hovered ? g_slider_knob_color : g_normal_color);
        dl->AddCircleFilled(ImVec2(knob_x, track_y), knob_radius + (active ? 1.0f : 0.0f),
            ImGui::ColorConvertFloat4ToU32(knob_col));
        dl->AddCircle(ImVec2(knob_x, track_y), knob_radius + (active ? 1.0f : 0.0f),
            IM_COL32(20, 24, 34, 255), 0, 1.2f);

        // Value badge on right
        ImGui::SameLine(label_w + slider_w + 6.0f);
        char buf[16];
        if (suffix && suffix[0] != '\0')
            std::snprintf(buf, sizeof(buf), "%d%s", *value, suffix);
        else
            std::snprintf(buf, sizeof(buf), "%d", *value);

        const ImVec2 val_sz = ImGui::CalcTextSize(buf);
        const ImVec2 val_p0 = ImGui::GetCursorScreenPos();
        const ImVec2 val_p1(val_p0.x + val_box_w, val_p0.y + row_h);
        dl->AddRectFilled(val_p0, val_p1, ImGui::ColorConvertFloat4ToU32(g_control_background_color), 3.0f);
        dl->AddRect(val_p0, val_p1, ImGui::ColorConvertFloat4ToU32(g_line_color), 3.0f, 0, 1.0f);
        dl->AddText(ImVec2(val_p0.x + (val_box_w - val_sz.x) * 0.5f, val_p0.y + (row_h - val_sz.y) * 0.5f),
            ImGui::ColorConvertFloat4ToU32(g_normal_color), buf);

        ImGui::Dummy(ImVec2(0.0f, row_h));
        ImGui::PopID();
        return changed;
    }
}

void DrawEspPreviewPopup(bool is_active, const ImVec2& menu_pos, const ImVec2& menu_size)
{
    static float s_preview_alpha = 0.0f;
    const float target_alpha = is_active ? 1.0f : 0.0f;

    if (g_disable_animations)
    {
        s_preview_alpha = target_alpha;
    }
    else
    {
        const float delta = ImGui::GetIO().DeltaTime * 11.0f;
        s_preview_alpha += (target_alpha - s_preview_alpha) * std::min(1.0f, delta);
    }

    if (s_preview_alpha <= 0.01f)
        return;

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float scale = g_ui_scale;
    const float preview_w = 286.0f * scale;
    const float preview_h = menu_size.y;
    const float spacing = 12.0f * scale;

    ImVec2 pos(menu_pos.x + menu_size.x + spacing, menu_pos.y);
    const float screen_right = viewport->WorkPos.x + viewport->WorkSize.x;
    if (pos.x + preview_w > screen_right)
    {
        const float left_pos = menu_pos.x - preview_w - spacing;
        if (left_pos >= viewport->WorkPos.x)
            pos.x = left_pos;
        else
            pos.x = std::clamp(pos.x, viewport->WorkPos.x, std::max(viewport->WorkPos.x, screen_right - preview_w));
    }

    // Gentle slide-in entrance
    const float slide_offset = (1.0f - s_preview_alpha) * 22.0f;
    pos.x += (pos.x > menu_pos.x) ? slide_offset : -slide_offset;

    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(ImVec2(preview_w, preview_h));

    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, s_preview_alpha);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f * scale, 12.0f * scale));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, g_menu_background_color);
    ImGui::PushStyleColor(ImGuiCol_Border, g_line_color);

    // Guaranteed NO SCROLLBAR: window flags strictly prevent any scrollbar from ever appearing
    ImGui::Begin("##LiveEspPreviewPopup", nullptr,
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoScrollWithMouse);

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const float avail_w = ImGui::GetContentRegionAvail().x;

    // ── 1. HEADER ─────────────────────────────────────────────────────────────
    const ImVec2 head_pos = ImGui::GetCursorScreenPos();
    DrawIcon(draw_list, SidebarIcon::Visuals, ImVec2(head_pos.x + 8.0f, head_pos.y + 8.0f), 13.0f,
        ImGui::ColorConvertFloat4ToU32(g_icon_color));

    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 22.0f);
    ImGui::TextColored(g_normal_color, "ESP Preview");

    // "LIVE" status badge with breathing dot
    const float pulse = (sinf(static_cast<float>(ImGui::GetTime()) * 4.0f) + 1.0f) * 0.5f;
    const ImU32 dot_glow = IM_COL32(0, 255, 120, static_cast<int>(140 + 115 * pulse));
    const float badge_right_x = head_pos.x + avail_w - 28.0f;
    const ImVec2 badge_dot(badge_right_x - 30.0f, head_pos.y + 9.0f);
    draw_list->AddCircleFilled(badge_dot, 3.0f, dot_glow);
    draw_list->AddCircle(badge_dot, 4.5f, dot_glow, 0, 1.0f);
    draw_list->AddText(ImVec2(badge_dot.x + 6.0f, head_pos.y + 1.0f), IM_COL32(50, 240, 130, 230), "LIVE");

    // Close button [x]
    ImGui::SameLine(avail_w - 14.0f);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.0f, 0.2f, 0.2f, 0.18f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(1.0f, 0.2f, 0.2f, 0.35f));
    if (ImGui::Button("##close_preview", ImVec2(18.0f, 18.0f)))
    {
        g_Settings.esp.showPreview = false;
    }
    const ImVec2 bmin = ImGui::GetItemRectMin();
    const ImVec2 bmax = ImGui::GetItemRectMax();
    draw_list->AddLine(ImVec2(bmin.x + 5.0f, bmin.y + 5.0f), ImVec2(bmax.x - 5.0f, bmax.y - 5.0f), IM_COL32(160, 175, 195, 200), 1.4f);
    draw_list->AddLine(ImVec2(bmin.x + 5.0f, bmax.y - 5.0f), ImVec2(bmax.x - 5.0f, bmin.y + 5.0f), IM_COL32(160, 175, 195, 200), 1.4f);
    ImGui::PopStyleColor(3);

    // Separator line
    ImVec4 sep_col = g_line_color;
    sep_col.w *= 0.75f;
    ImGui::PushStyleColor(ImGuiCol_Separator, sep_col);
    ImGui::Separator();
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0.0f, 2.0f));

    // ── 2. PREVIEW CANVAS (Compact 160px height) ──────────────────────────────
    const ImVec2 canvas_p0 = ImGui::GetCursorScreenPos();
    const float canvas_h = 160.0f * scale;
    const ImVec2 canvas_p1(canvas_p0.x + avail_w, canvas_p0.y + canvas_h);

    // Canvas card background & subtle sci-fi border
    draw_list->AddRectFilled(canvas_p0, canvas_p1, IM_COL32(10, 14, 22, 220), 6.0f);
    draw_list->AddRect(canvas_p0, canvas_p1, IM_COL32(32, 44, 64, 180), 6.0f, 0, 1.0f);

    // Faint tactical HUD crosshairs / reticle ticks
    const float cx = canvas_p0.x + avail_w * 0.5f;
    const float cy = canvas_p0.y + canvas_h * 0.5f;
    draw_list->AddLine(ImVec2(cx, canvas_p0.y + 6.0f), ImVec2(cx, canvas_p1.y - 6.0f), IM_COL32(28, 38, 56, 50), 1.0f);
    draw_list->AddLine(ImVec2(canvas_p0.x + 6.0f, cy), ImVec2(canvas_p1.x - 6.0f, cy), IM_COL32(28, 38, 56, 50), 1.0f);

    // Corner brackets
    const float brk_len = 7.0f;
    const ImU32 brk_col = IM_COL32(60, 80, 115, 120);
    draw_list->AddLine(canvas_p0, ImVec2(canvas_p0.x + brk_len, canvas_p0.y), brk_col, 1.2f);
    draw_list->AddLine(canvas_p0, ImVec2(canvas_p0.x, canvas_p0.y + brk_len), brk_col, 1.2f);
    draw_list->AddLine(ImVec2(canvas_p1.x, canvas_p0.y), ImVec2(canvas_p1.x - brk_len, canvas_p0.y), brk_col, 1.2f);
    draw_list->AddLine(ImVec2(canvas_p1.x, canvas_p0.y), ImVec2(canvas_p1.x, canvas_p0.y + brk_len), brk_col, 1.2f);
    draw_list->AddLine(ImVec2(canvas_p0.x, canvas_p1.y), ImVec2(canvas_p0.x + brk_len, canvas_p1.y), brk_col, 1.2f);
    draw_list->AddLine(ImVec2(canvas_p0.x, canvas_p1.y), ImVec2(canvas_p0.x, canvas_p1.y - brk_len), brk_col, 1.2f);
    draw_list->AddLine(canvas_p1, ImVec2(canvas_p1.x - brk_len, canvas_p1.y), brk_col, 1.2f);
    draw_list->AddLine(canvas_p1, ImVec2(canvas_p1.x, canvas_p1.y - brk_len), brk_col, 1.2f);

    // ── ANATOMICAL GEOMETRY & LANDMARKS (Calculated from CS2 Terrorist model) ───
    const bool isDucking = (s_sim.stance == 1);
    const float feet_y = canvas_p1.y - 18.0f;

    // Model sizing: standing = 118px, crouching = 90px (aspect ratio 222 / 612 = 0.3627)
    const float model_h = isDucking ? 90.0f : 118.0f;
    const float model_w = model_h * (222.0f / 612.0f);

    const ImVec2 model_p0(cx - model_w * 0.5f, feet_y - model_h);
    const ImVec2 model_p1(cx + model_w * 0.5f, feet_y);

    auto GetLandmark = [&](float rx, float ry) -> ImVec2 {
        return ImVec2(model_p0.x + model_w * rx, model_p0.y + model_h * ry);
    };

    const ImVec2 head_c     = GetLandmark(0.486f, 0.082f);
    const ImVec2 neck_c     = GetLandmark(0.480f, 0.142f);
    const ImVec2 chest_c    = GetLandmark(0.486f, 0.230f);
    const ImVec2 spine_c    = GetLandmark(0.486f, 0.340f);
    const ImVec2 pelvis_c   = GetLandmark(0.486f, 0.450f);

    const ImVec2 sh_r       = GetLandmark(0.280f, 0.200f);
    const ImVec2 arm_r_elb  = GetLandmark(0.160f, 0.376f);
    const ImVec2 arm_r_hnd  = GetLandmark(0.080f, 0.540f);

    const ImVec2 sh_l       = GetLandmark(0.700f, 0.200f);
    const ImVec2 arm_l_elb  = GetLandmark(0.760f, 0.376f);
    const ImVec2 arm_l_hnd  = GetLandmark(0.860f, 0.520f);

    const ImVec2 hip_r      = GetLandmark(0.400f, 0.490f);
    const ImVec2 leg_r_knee = GetLandmark(0.380f, 0.770f);
    const ImVec2 leg_r_foot = GetLandmark(0.340f, 0.960f);

    const ImVec2 hip_l      = GetLandmark(0.600f, 0.490f);
    const ImVec2 leg_l_knee = GetLandmark(0.650f, 0.750f);
    const ImVec2 leg_l_foot = GetLandmark(0.700f, 0.960f);

    const float box_w = model_w + 16.0f;
    const float box_top = model_p0.y - 3.0f;
    const float box_bottom = model_p1.y + 1.0f;
    const float box_left = cx - box_w * 0.5f;
    const float box_right = cx + box_w * 0.5f;

    // ── CHARACTER MODEL RENDERING (Replaces old wireframe stickman) ───────────
    EnsureModelTextureLoaded();
    if (s_modelTexture != nullptr)
    {
        draw_list->AddImage(
            reinterpret_cast<ImTextureID>(s_modelTexture),
            model_p0,
            model_p1,
            ImVec2(0.0f, 0.0f),
            ImVec2(1.0f, 1.0f),
            IM_COL32(255, 255, 255, 255)
        );
    }
    else
    {
        draw_list->AddRectFilled(model_p0, model_p1, IM_COL32(25, 35, 50, 180), 4.0f);
    }

    // ── LIVE ESP OVERLAYS ─────────────────────────────────────────────────────

    // 1. Chinese Hat
    if (g_Settings.esp.chineseHat)
    {
        RGBs hatRgb = GetColorForMode(g_Settings.esp.colorModeChineseHat, g_Settings.esp.speedChineseHat, g_Settings.esp.chineseHatColor);
        const ImU32 hatCol = ToImU32(hatRgb, 0.9f);
        const ImVec2 apex(head_c.x, head_c.y - 14.0f);
        const ImVec2 rim_l(head_c.x - 11.0f, head_c.y - 5.0f);
        const ImVec2 rim_r(head_c.x + 11.0f, head_c.y - 5.0f);
        draw_list->AddTriangleFilled(apex, rim_l, rim_r, (hatCol & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 45));
        draw_list->AddLine(apex, rim_l, hatCol, 1.2f);
        draw_list->AddLine(apex, rim_r, hatCol, 1.2f);
        draw_list->AddLine(rim_l, rim_r, hatCol, 1.2f);
    }

    // 2. Enemy FOV Indicator
    if (g_Settings.esp.enemyFovIndicator)
    {
        RGBs fovRgb = GetColorForMode(g_Settings.esp.colorModeEnemyFov, g_Settings.esp.speedEnemyFov, g_Settings.esp.enemyFovColor);
        const ImU32 fovCol = ToImU32(fovRgb);
        const ImVec2 ray_end(head_c.x - 26.0f, head_c.y - 8.0f);
        draw_list->AddLine(head_c, ray_end, fovCol, std::clamp(g_Settings.esp.enemyFovThickness, 1.0f, 3.0f));
        draw_list->AddCircleFilled(ray_end, 2.0f, fovCol);
    }

    // 3. Movement Prediction
    if (g_Settings.esp.movementPrediction)
    {
        RGBs predRgb = GetColorForMode(g_Settings.esp.colorModeMovementPrediction, g_Settings.esp.speedMovementPrediction, g_Settings.esp.movementPredictionColor);
        const ImU32 predCol = ToImU32(predRgb);
        const ImVec2 pred_start(cx, feet_y);
        const ImVec2 pred_end(cx + 20.0f, feet_y + 8.0f);
        draw_list->AddLine(pred_start, pred_end, predCol, std::clamp(g_Settings.esp.movementPredictionThickness, 1.0f, 3.0f));
        draw_list->AddCircleFilled(pred_end, 2.0f, predCol);
    }

    // 4. Out of FOV Arrows
    if (g_Settings.esp.outOfFovArrows)
    {
        RGBs arrRgb = GetColorForMode(g_Settings.esp.colorModeArrows, g_Settings.esp.speedArrows, g_Settings.esp.arrowColor);
        const ImU32 arrCol = ToImU32(arrRgb);
        const ImVec2 arrow_tip(canvas_p0.x + 12.0f, canvas_p0.y + 16.0f);
        const ImVec2 a1(arrow_tip.x + 9.0f, arrow_tip.y - 4.5f);
        const ImVec2 a2(arrow_tip.x + 4.5f, arrow_tip.y + 9.0f);
        draw_list->AddTriangleFilled(arrow_tip, a1, a2, arrCol);
        draw_list->AddTriangle(arrow_tip, a1, a2, IM_COL32(0, 0, 0, 180), 1.0f);
    }

    // 5. Skeleton
    if (g_Settings.esp.skeleton)
    {
        RGBs skelRgb = GetColorForMode(g_Settings.esp.colorModeSkeleton, g_Settings.esp.speedSkeleton, g_Settings.esp.skeletonColor);
        const ImU32 skelCol = ToImU32(skelRgb);
        const float thick = std::clamp(g_Settings.esp.skeletonLineThickness, 1.0f, 3.5f);

        auto Bone = [&](const ImVec2& a, const ImVec2& b) {
            draw_list->AddLine(a, b, skelCol, thick);
        };
        auto Joint = [&](const ImVec2& pt) {
            draw_list->AddCircleFilled(pt, thick * 0.8f + 1.0f, skelCol);
        };

        // Spine
        Bone(head_c, neck_c);
        Bone(neck_c, chest_c);
        Bone(chest_c, spine_c);
        Bone(spine_c, pelvis_c);

        // Arms
        Bone(chest_c, sh_l);
        Bone(sh_l, arm_l_elb);
        Bone(arm_l_elb, arm_l_hnd);
        Bone(chest_c, sh_r);
        Bone(sh_r, arm_r_elb);
        Bone(arm_r_elb, arm_r_hnd);

        // Legs
        Bone(pelvis_c, hip_l);
        Bone(hip_l, leg_l_knee);
        Bone(leg_l_knee, leg_l_foot);
        Bone(pelvis_c, hip_r);
        Bone(hip_r, leg_r_knee);
        Bone(leg_r_knee, leg_r_foot);

        // Joints
        Joint(head_c);
        Joint(neck_c);
        Joint(chest_c);
        Joint(spine_c);
        Joint(pelvis_c);
        Joint(arm_l_elb); Joint(arm_l_hnd);
        Joint(arm_r_elb); Joint(arm_r_hnd);
        Joint(leg_l_knee); Joint(leg_l_foot);
        Joint(leg_r_knee); Joint(leg_r_foot);
    }

    // 6. 3D Box
    if (g_Settings.esp.box3D)
    {
        RGBs boxRgb = GetColorForMode(g_Settings.esp.colorModeBox, g_Settings.esp.speedBox, g_Settings.esp.boxColor);
        const ImU32 boxCol = ToImU32(boxRgb);
        const float bThick = std::clamp(g_Settings.esp.box3DThickness, 1.0f, 3.5f);
        const float offX = 9.0f;
        const float offY = -6.0f;

        // Front Face
        const ImVec2 f1(box_left, box_top);
        const ImVec2 f2(box_right, box_top);
        const ImVec2 f3(box_right, box_bottom);
        const ImVec2 f4(box_left, box_bottom);

        // Back Face
        const ImVec2 b1(f1.x + offX, f1.y + offY);
        const ImVec2 b2(f2.x + offX, f2.y + offY);
        const ImVec2 b3(f3.x + offX, f3.y + offY);
        const ImVec2 b4(f4.x + offX, f4.y + offY);

        // Front rect
        draw_list->AddQuad(f1, f2, f3, f4, boxCol, bThick);
        // Back rect
        draw_list->AddQuad(b1, b2, b3, b4, (boxCol & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 160), bThick * 0.85f);
        // Connecting edges
        draw_list->AddLine(f1, b1, boxCol, bThick);
        draw_list->AddLine(f2, b2, boxCol, bThick);
        draw_list->AddLine(f3, b3, boxCol, bThick);
        draw_list->AddLine(f4, b4, boxCol, bThick);
    }
    // 7. 2D Box
    else if (g_Settings.esp.box)
    {
        RGBs boxRgb = GetColorForMode(g_Settings.esp.colorModeBox, g_Settings.esp.speedBox, g_Settings.esp.boxColor);
        const ImU32 boxCol = ToImU32(boxRgb);

        if (g_Settings.esp.espOutline)
        {
            draw_list->AddRect(ImVec2(box_left - 1.0f, box_top - 1.0f),
                ImVec2(box_right + 1.0f, box_bottom + 1.0f), IM_COL32(0, 0, 0, 220), 0.0f, 0, 1.0f);
            draw_list->AddRect(ImVec2(box_left + 1.0f, box_top + 1.0f),
                ImVec2(box_right - 1.0f, box_bottom - 1.0f), IM_COL32(0, 0, 0, 220), 0.0f, 0, 1.0f);
        }
        draw_list->AddRect(ImVec2(box_left, box_top), ImVec2(box_right, box_bottom), boxCol, 0.0f, 0, 1.2f);
    }

    // 8. Health Bar & Health Text
    if (g_Settings.esp.health)
    {
        const float bar_x = box_left - 5.0f;
        const float total_h = box_bottom - box_top;
        const float fill_pct = std::clamp(s_sim.health / 100.0f, 0.0f, 1.0f);
        const float fill_h = total_h * fill_pct;

        // Background track
        draw_list->AddLine(ImVec2(bar_x, box_bottom), ImVec2(bar_x, box_top), IM_COL32(20, 24, 34, 230), 2.2f);

        // Fill
        RGBs hpRgb;
        if (g_Settings.esp.healthBarColorByHp)
        {
            hpRgb = { 1.0f - fill_pct, fill_pct, 0.0f };
        }
        else
        {
            hpRgb = GetColorForMode(g_Settings.esp.colorModeHealth, g_Settings.esp.speedHealth, g_Settings.esp.healthColor);
        }
        const ImU32 hpCol = ToImU32(hpRgb);
        draw_list->AddLine(ImVec2(bar_x, box_bottom), ImVec2(bar_x, box_bottom - fill_h), hpCol, 2.2f);

        // Health Text
        if (g_Settings.esp.healTextEsp)
        {
            char hpBuf[16];
            std::snprintf(hpBuf, sizeof(hpBuf), "%d", s_sim.health);
            const ImVec2 hpSz = ImGui::CalcTextSize(hpBuf);
            draw_list->AddText(ImVec2(bar_x - hpSz.x - 3.0f, box_bottom - fill_h - hpSz.y * 0.5f),
                ToImU32(g_Settings.esp.healTextColor), hpBuf);
        }
    }

    // 9. Player Name
    if (g_Settings.esp.nameEsp)
    {
        RGBs nameRgb = GetColorForMode(g_Settings.esp.colorModeNameEsp, g_Settings.esp.speedNameEsp, g_Settings.esp.nameColor);
        const char* nameStr = "Enemy";
        const ImVec2 nameSz = ImGui::CalcTextSize(nameStr);
        draw_list->AddText(ImVec2(cx - nameSz.x * 0.5f, box_top - nameSz.y - 2.0f), ToImU32(nameRgb), nameStr);
    }

    // 10. Weapon (Icon or Text)
    float cur_bottom_y = box_bottom + 2.0f;
    if (g_Settings.esp.weaponEsp)
    {
        RGBs wepRgb = GetColorForMode(g_Settings.esp.colorModeWeaponEsp, g_Settings.esp.speedWeaponEsp, g_Settings.esp.weaponColor);
        const ImU32 wepCol = ToImU32(wepRgb);

        if (g_Settings.esp.useWeaponIcons && WeaponIconFont)
        {
            const char* wepIcon = "W"; // AK-47 icon glyph
            const float iconSz = std::clamp(g_Settings.esp.weaponIconSize * 0.8f, 8.0f, 16.0f);
            const ImVec2 iconTextSz = WeaponIconFont->CalcTextSizeA(iconSz, FLT_MAX, 0.0f, wepIcon);
            draw_list->AddText(WeaponIconFont, iconSz, ImVec2(cx - iconTextSz.x * 0.5f, cur_bottom_y), wepCol, wepIcon);
            cur_bottom_y += iconTextSz.y + 1.0f;
        }
        else
        {
            const char* wepText = "AK-47";
            const ImVec2 wepSz = ImGui::CalcTextSize(wepText);
            draw_list->AddText(ImVec2(cx - wepSz.x * 0.5f, cur_bottom_y), wepCol, wepText);
            cur_bottom_y += wepSz.y + 1.0f;
        }
    }

    // 11. Distance
    if (g_Settings.esp.distanceEsp)
    {
        RGBs distRgb = GetColorForMode(g_Settings.esp.colorModeDistanceEsp, g_Settings.esp.speedDistanceEsp, g_Settings.esp.distanceColor);
        char distBuf[24];
        std::snprintf(distBuf, sizeof(distBuf), "%dm", s_sim.distance);
        const ImVec2 distSz = ImGui::CalcTextSize(distBuf);
        draw_list->AddText(ImVec2(cx - distSz.x * 0.5f, cur_bottom_y), ToImU32(distRgb), distBuf);
    }

    // 12. Player Flags & Badges (Right side of Box)
    const bool showAnyFlag = g_Settings.esp.playerFlags;
    if (showAnyFlag)
    {
        RGBs flagRgb = GetColorForMode(g_Settings.esp.colorModePlayerFlags, g_Settings.esp.speedPlayerFlags, g_Settings.esp.playerFlagsColor);
        const ImU32 flagCol = ToImU32(flagRgb);
        float flag_y = box_top;
        const float flag_x = box_right + 5.0f;
        const float font_sz = std::clamp(g_Settings.esp.playerFlagsFontSize * 0.85f, 8.0f, 14.0f);
        const float step_y = font_sz + 1.0f;

        auto DrawFlag = [&](const char* text) {
            draw_list->AddText(nullptr, font_sz, ImVec2(flag_x, flag_y), flagCol, text);
            flag_y += step_y;
        };

        if (g_Settings.esp.flagScoped && s_sim.scoped)        DrawFlag("SCOPED");
        if (g_Settings.esp.flagFlashed && s_sim.flashed)      DrawFlag("FLASHED");
        if (g_Settings.esp.flagDucking && isDucking)          DrawFlag("DUCK");
        if (g_Settings.esp.flagReloading && s_sim.reloading)  DrawFlag("RELOAD");
        if (g_Settings.esp.flagDefusing && s_sim.defusing)    DrawFlag("DEFUSING");
        if (g_Settings.esp.flagPlanting && s_sim.planting)    DrawFlag("PLANTING");

        if (g_Settings.esp.money)
        {
            RGBs mCol = GetColorForMode(g_Settings.esp.colorModeMoney, g_Settings.esp.speedMoney, g_Settings.esp.moneyColor);
            draw_list->AddText(nullptr, font_sz, ImVec2(flag_x, flag_y), ToImU32(mCol), "$3,400");
            flag_y += step_y;
        }
        if (g_Settings.esp.helmet)
        {
            RGBs hCol = GetColorForMode(g_Settings.esp.colorModeHelmet, g_Settings.esp.speedHelmet, g_Settings.esp.helmetColor);
            if (g_Settings.esp.useHelmetIcon && WeaponIconFont)
            {
                draw_list->AddText(WeaponIconFont, g_Settings.esp.helmetIconSize * 0.8f, ImVec2(flag_x, flag_y), ToImU32(hCol), "p");
                flag_y += g_Settings.esp.helmetIconSize * 0.8f + 1.0f;
            }
            else
            {
                draw_list->AddText(nullptr, font_sz, ImVec2(flag_x, flag_y), ToImU32(hCol), "[H]");
                flag_y += step_y;
            }
        }
        if (g_Settings.esp.defuseKit)
        {
            RGBs kCol = GetColorForMode(g_Settings.esp.colorModeDefuseKit, g_Settings.esp.speedDefuseKit, g_Settings.esp.defuseKitColor);
            if (g_Settings.esp.useDefuseKitIcon && WeaponIconFont)
            {
                draw_list->AddText(WeaponIconFont, g_Settings.esp.defuseKitIconSize * 0.8f, ImVec2(flag_x, flag_y), ToImU32(kCol), "r");
                flag_y += g_Settings.esp.defuseKitIconSize * 0.8f + 1.0f;
            }
            else
            {
                draw_list->AddText(nullptr, font_sz, ImVec2(flag_x, flag_y), ToImU32(kCol), "[KIT]");
                flag_y += step_y;
            }
        }
        if (g_Settings.esp.c4Carrier)
        {
            RGBs cCol = GetColorForMode(g_Settings.esp.colorModeC4Carrier, g_Settings.esp.speedC4Carrier, g_Settings.esp.c4CarrierColor);
            if (g_Settings.esp.useC4Icon && WeaponIconFont)
            {
                draw_list->AddText(WeaponIconFont, g_Settings.esp.c4IconSize * 0.8f, ImVec2(flag_x, flag_y), ToImU32(cCol), "o");
                flag_y += g_Settings.esp.c4IconSize * 0.8f + 1.0f;
            }
            else
            {
                draw_list->AddText(nullptr, font_sz, ImVec2(flag_x, flag_y), ToImU32(cCol), "[C4]");
                flag_y += step_y;
            }
        }
    }

    // Advance cursor past the preview canvas
    ImGui::Dummy(ImVec2(0.0f, canvas_h + 4.0f));

    // ── 3. INTERACTIVE SIMULATION CONTROLS (Compact and perfectly fitted) ─────
    ImGui::PushID("##esp_preview_controls");

    // Stance Buttons (Standing vs Crouching)
    const float stance_btn_w = (avail_w - 6.0f) * 0.5f;
    const float stance_btn_h = 22.0f;
    if (ui::Button("Standing", ImVec2(stance_btn_w, stance_btn_h), g_menu_accent,
        s_sim.stance == 0 ? ui::ButtonStyle::Primary : ui::ButtonStyle::Default))
    {
        s_sim.stance = 0;
    }
    ImGui::SameLine(0.0f, 6.0f);
    if (ui::Button("Crouching", ImVec2(stance_btn_w, stance_btn_h), g_menu_accent,
        s_sim.stance == 1 ? ui::ButtonStyle::Primary : ui::ButtonStyle::Default))
    {
        s_sim.stance = 1;
    }

    ImGui::Dummy(ImVec2(0.0f, 2.0f));

    // Compact single-line sliders (Height & Distance take only 18px each)
    DrawCompactSlider("Health", &s_sim.health, 1, 100, "", g_menu_accent);
    ImGui::Dummy(ImVec2(0.0f, 1.0f));
    DrawCompactSlider("Distance", &s_sim.distance, 5, 100, "m", g_menu_accent);

    ImGui::Dummy(ImVec2(0.0f, 3.0f));

    // Scenario Toggle Chips
    ImGui::TextColored(g_inactive_color, "TEST FLAGS");
    ImGui::Dummy(ImVec2(0.0f, 1.0f));
    const float chip_w = (avail_w - 9.0f) / 4.0f;
    const float chip_h = 20.0f;
    if (ui::Button("Scoped", ImVec2(chip_w, chip_h), g_menu_accent,
        s_sim.scoped ? ui::ButtonStyle::Primary : ui::ButtonStyle::Default))
    {
        s_sim.scoped = !s_sim.scoped;
        g_Settings.esp.playerFlags = true;
    }
    ImGui::SameLine(0.0f, 3.0f);
    if (ui::Button("Flash", ImVec2(chip_w, chip_h), g_menu_accent,
        s_sim.flashed ? ui::ButtonStyle::Primary : ui::ButtonStyle::Default))
    {
        s_sim.flashed = !s_sim.flashed;
        g_Settings.esp.playerFlags = true;
    }
    ImGui::SameLine(0.0f, 3.0f);
    if (ui::Button("Reload", ImVec2(chip_w, chip_h), g_menu_accent,
        s_sim.reloading ? ui::ButtonStyle::Primary : ui::ButtonStyle::Default))
    {
        s_sim.reloading = !s_sim.reloading;
        g_Settings.esp.playerFlags = true;
    }
    ImGui::SameLine(0.0f, 3.0f);
    if (ui::Button("Plant", ImVec2(chip_w, chip_h), g_menu_accent,
        s_sim.planting ? ui::ButtonStyle::Primary : ui::ButtonStyle::Default))
    {
        s_sim.planting = !s_sim.planting;
        g_Settings.esp.playerFlags = true;
    }

    ImGui::Dummy(ImVec2(0.0f, 3.0f));

    // Quick ESP Feature Toggles Row
    ImGui::TextColored(g_inactive_color, "QUICK TOGGLES");
    ImGui::Dummy(ImVec2(0.0f, 1.0f));
    const float q_w = (avail_w - 16.0f) / 5.0f;
    const float q_h = 20.0f;
    if (ui::Button("Box", ImVec2(q_w, q_h), g_menu_accent,
        g_Settings.esp.box ? ui::ButtonStyle::Primary : ui::ButtonStyle::Default))
    {
        g_Settings.esp.box = !g_Settings.esp.box;
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (ui::Button("Skel", ImVec2(q_w, q_h), g_menu_accent,
        g_Settings.esp.skeleton ? ui::ButtonStyle::Primary : ui::ButtonStyle::Default))
    {
        g_Settings.esp.skeleton = !g_Settings.esp.skeleton;
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (ui::Button("HP", ImVec2(q_w, q_h), g_menu_accent,
        g_Settings.esp.health ? ui::ButtonStyle::Primary : ui::ButtonStyle::Default))
    {
        g_Settings.esp.health = !g_Settings.esp.health;
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (ui::Button("Name", ImVec2(q_w, q_h), g_menu_accent,
        g_Settings.esp.nameEsp ? ui::ButtonStyle::Primary : ui::ButtonStyle::Default))
    {
        g_Settings.esp.nameEsp = !g_Settings.esp.nameEsp;
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (ui::Button("Wep", ImVec2(q_w, q_h), g_menu_accent,
        g_Settings.esp.weaponEsp ? ui::ButtonStyle::Primary : ui::ButtonStyle::Default))
    {
        g_Settings.esp.weaponEsp = !g_Settings.esp.weaponEsp;
    }

    ImGui::PopID();

    ImGui::End();

    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(4);
}
