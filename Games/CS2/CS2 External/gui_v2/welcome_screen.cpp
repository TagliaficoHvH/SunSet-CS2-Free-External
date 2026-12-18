#include "welcome_screen.h"
#include "draw_helpers.h"
#include "app_context.h"
#include "../Core/AppState.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cmath>
#include <algorithm>
#include <vector>
#include <cstdlib>
#include <string>

extern ImFont* g_UiFont;
extern ImFont* g_UiFontBold;

namespace WelcomeScreen {

    struct EmberParticle {
        ImVec2 pos;
        float velY;
        float velX;
        float life;
        float maxLife;
        float size;
        float seed;
        ImU32 baseColor;
    };

    static std::vector<EmberParticle> s_embers;
    static bool s_blurEnabled = false;
    static bool s_firstFrame = true;

    void Trigger() {
        g_AppState.welcomeActive = true;
        g_AppState.welcomeTimer = 0.0f;
        g_AppState.welcomeAlpha = 0.0f;
        g_AppState.welcomeFadingOut = false;
        s_blurEnabled = false;
        s_firstFrame = true;
    }

    bool IsActive() {
        return g_AppState.welcomeActive;
    }

    bool Render(HWND window) {
        if (!g_AppState.welcomeActive)
            return false;

        // Discard massive initial DeltaTime from application startup / offset updater freeze
        float dt = 0.016f;
        if (s_firstFrame) {
            g_AppState.welcomeTimer = 0.0f;
            g_AppState.welcomeAlpha = 0.0f;
            g_AppState.welcomeFadingOut = false;
            s_firstFrame = false;
                dt = 0.0f; // First frame renders strictly at t = 0.0s
        } else {
            // Clamp dt to max 33ms (30 FPS) so lag spikes never skip the animation
            const float rawDt = ImGui::GetIO().DeltaTime;
            dt = std::clamp(rawDt, 0.0001f, 0.033f);
        }

        g_AppState.welcomeTimer += dt;
        const float timer = g_AppState.welcomeTimer;

        // 1. Enable Fullscreen DWM Blur when welcome screen starts
        if (!s_blurEnabled && window) {
            EnableFullscreenBlur(window, true);
            s_blurEnabled = true;
        }

        // 2. Alpha management & user input (Skip)
        float& alpha = g_AppState.welcomeAlpha;
        bool& fadingOut = g_AppState.welcomeFadingOut;

        // Smooth cinematic Fade In over 0.50s directly bound to timer
        if (!fadingOut) {
            alpha = std::clamp(timer / 0.50f, 0.0f, 1.0f);
        }

        // Check for skip input (mouse click or space/enter/insert/esc key)
        const bool userSkip = (timer > 0.40f) && (
            ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1) ||
            (GetAsyncKeyState(VK_SPACE) & 0x8000) != 0 ||
            (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0 ||
            (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0 ||
            (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0
        );

        // Extended display time (4.5s) or immediate skip
        if ((timer >= 4.5f || userSkip) && !fadingOut) {
            fadingOut = true;
        }

        // Smooth Fade Out over 0.35s
        if (fadingOut) {
            alpha = (std::max)(0.0f, alpha - dt / 0.35f);
            if (alpha <= 0.001f) {
                g_AppState.welcomeActive = false;
                fadingOut = false;
                s_blurEnabled = false;
                s_firstFrame = true;
        
                // Restore sidebar blur for normal menu
                if (window) {
                    EnableSidebarBlur(window);
                }
                return false;
            }
        }

        const ImGuiViewport* vp = ImGui::GetMainViewport();

        // 3. Coordinate & Entrance Animation Calculations
        const ImVec2 p0 = vp->WorkPos;
        const ImVec2 p1 = ImVec2(p0.x + vp->WorkSize.x, p0.y + vp->WorkSize.y);
        const ImVec2 center = ImVec2(p0.x + vp->WorkSize.x * 0.5f, p0.y + vp->WorkSize.y * 0.5f);
        const float scale = g_ui_scale;

        // Dramatic, smooth Pop-In Entrance Curve (0.70s duration)
        const float enterT = std::clamp(timer / 0.70f, 0.0f, 1.0f);
        // Elastic cubic ease-out
        const float easeOut = 1.0f - powf(1.0f - enterT, 3.0f);

        // Scale zooms in from 0.75 -> 1.0 with a gentle spring bounce settle
        float popScale = 0.75f + 0.25f * easeOut;
        if (enterT < 1.0f) {
            popScale += 0.035f * sinf(enterT * 3.14159f) * (1.0f - enterT);
        }

        // Glides upward from +40px below center into place
        float slideOffsetY = (1.0f - easeOut) * 40.0f * scale;

        // Exit animation (shrinks slightly and glides away on fade-out)
        if (fadingOut) {
            float exitProgress = (std::max)(0.0f, 1.0f - alpha);
            popScale = 1.0f - 0.06f * exitProgress;
            slideOffsetY = -exitProgress * 14.0f * scale;
        }

        // Subtle ambient floating motion while active
        const float idleFloat = sinf(timer * 1.5f) * 2.5f * scale;
        const ImVec2 animCenter = ImVec2(center.x, center.y + slideOffsetY + idleFloat);

        ImDrawList* dl = ImGui::GetForegroundDrawList();

        // 4. Fullscreen Frosted Dark Vignette Backdrop
        const ImU32 bgCol = IM_COL32(12, 6, 8, static_cast<int>(232.0f * alpha));
        dl->AddRectFilled(p0, p1, bgCol);

        // 5. Subtle Ambient Blue Bloom
        const float bloomPulse = 0.5f + 0.5f * sinf(timer * 2.0f);
        const float bloomRadius = (280.0f + bloomPulse * 30.0f) * scale * popScale;
        for (int b = 4; b >= 1; --b) {
            float r = bloomRadius * ((float)b / 4.0f);
            int bloomAlpha = static_cast<int>((18.0f * (1.0f - (float)b / 5.0f)) * alpha);
            dl->AddCircleFilled(animCenter, r, IM_COL32(255, 120, 30, bloomAlpha), 48);
        }

        // 6. Ambient Floating Micro-Sparks (28 clean drifting particles)
        if (s_embers.empty()) {
            s_embers.resize(28);
            for (size_t i = 0; i < s_embers.size(); ++i) {
                float ox = ((float)(rand() % 960) - 480.0f) * scale;
                float oy = ((float)(rand() % 360) - 100.0f) * scale;
                s_embers[i].pos = ImVec2(center.x + ox, center.y + oy);
                s_embers[i].velY = -(18.0f + (float)(rand() % 24)) * scale;
                s_embers[i].velX = ((float)(rand() % 16) - 8.0f) * scale;
                s_embers[i].maxLife = 2.6f + (float)(rand() % 160) / 100.0f;
                s_embers[i].life = (float)(rand() % 200) / 100.0f;
                s_embers[i].size = (1.2f + (float)(rand() % 18) / 10.0f) * scale;
                s_embers[i].seed = (float)i * 1.63f;

                int cType = rand() % 3;
                if (cType == 0) s_embers[i].baseColor = IM_COL32(255, 130, 40, 255);     // Sunset Orange
                else if (cType == 1) s_embers[i].baseColor = IM_COL32(255, 190, 90, 255);  // Golden Ember
                else s_embers[i].baseColor = IM_COL32(255, 225, 190, 255);               // Warm Spark
            }
        }

        for (auto& ember : s_embers) {
            ember.life += dt;
            if (ember.life >= ember.maxLife) {
                ember.life = 0.0f;
                ember.pos.x = animCenter.x + ((float)(rand() % 900) - 450.0f) * scale;
                ember.pos.y = animCenter.y + (90.0f + (float)(rand() % 80)) * scale;
            }
            float lifeProgress = ember.life / ember.maxLife;
            float emberAlpha = sinf(lifeProgress * 3.14159f) * alpha;
            ember.pos.y += ember.velY * dt;
            ember.pos.x += sinf(timer * 1.8f + ember.seed) * 14.0f * scale * dt;

            ImU32 coreCol = (ember.baseColor & 0x00FFFFFF) | (static_cast<int>(200.0f * emberAlpha) << 24);
            ImU32 glowCol = (ember.baseColor & 0x00FFFFFF) | (static_cast<int>(40.0f * emberAlpha) << 24);
            dl->AddCircleFilled(ember.pos, ember.size * 2.2f, glowCol, 10);
            dl->AddCircleFilled(ember.pos, ember.size, coreCol, 10);
        }

        // 7. Minimalist Glass Card Container
        const float cardW = 710.0f * scale * popScale;
        const float cardH = 275.0f * scale * popScale;
        const ImVec2 cardMin(animCenter.x - cardW * 0.5f, animCenter.y - cardH * 0.5f);
        const ImVec2 cardMax(animCenter.x + cardW * 0.5f, animCenter.y + cardH * 0.5f);
        const float cardRounding = 14.0f * scale * popScale;

        // Subtle outer border glow
        dl->AddRect(
            ImVec2(cardMin.x - 1.0f, cardMin.y - 1.0f),
            ImVec2(cardMax.x + 1.0f, cardMax.y + 1.0f),
            IM_COL32(255, 120, 30, static_cast<int>(30.0f * alpha)),
            cardRounding + 1.0f, 0, 2.0f * scale
        );

        // Minimal obsidian glass background fill
        dl->AddRectFilled(cardMin, cardMax, IM_COL32(16, 9, 11, static_cast<int>(222.0f * alpha)), cardRounding);

        // Crisp 1px cyan border
        dl->AddRect(cardMin, cardMax, IM_COL32(255, 150, 55, static_cast<int>(80.0f * alpha)), cardRounding, 0, 1.0f);

        // Refined top edge accent highlight
        const float topAccentW = 200.0f * scale * popScale;
        dl->AddLine(
            ImVec2(animCenter.x - topAccentW * 0.5f, cardMin.y),
            ImVec2(animCenter.x + topAccentW * 0.5f, cardMin.y),
            IM_COL32(255, 175, 85, static_cast<int>(150.0f * alpha)),
            1.6f * scale
        );

        // 8. Staggered Top Tag: [ ●  SUNSET CS2 ] (Enters at 0.10s)
        ImFont* regularFont = g_UiFont ? g_UiFont : ImGui::GetFont();
        ImFont* titleFont = g_UiFontBold ? g_UiFontBold : regularFont;

        const float tagAlpha = std::clamp((timer - 0.08f) / 0.35f, 0.0f, 1.0f) * alpha;
        const float tagFontSize = 12.0f * scale * popScale;
        const char* tagText = "SUNSET CS2";
        const ImVec2 tagTextSz = regularFont->CalcTextSizeA(tagFontSize, FLT_MAX, 0.0f, tagText);
        const float dotRadius = 3.0f * scale * popScale;
        const float tagTotalW = (dotRadius * 2.0f + 7.0f * scale + tagTextSz.x);
        const float tagY = animCenter.y - 78.0f * scale * popScale;
        const float tagStartX = animCenter.x - tagTotalW * 0.5f;

        // Glowing cyan status dot
        dl->AddCircleFilled(
            ImVec2(tagStartX + dotRadius, tagY + tagTextSz.y * 0.5f),
            dotRadius * 1.8f,
            IM_COL32(255, 150, 50, static_cast<int>(70.0f * tagAlpha)), 12
        );
        dl->AddCircleFilled(
            ImVec2(tagStartX + dotRadius, tagY + tagTextSz.y * 0.5f),
            dotRadius,
            IM_COL32(255, 195, 95, static_cast<int>(245.0f * tagAlpha)), 12
        );

        // Tag text
        dl->AddText(regularFont, tagFontSize,
            ImVec2(tagStartX + dotRadius * 2.0f + 7.0f * scale, tagY),
            IM_COL32(255, 195, 135, static_cast<int>(215.0f * tagAlpha)), tagText);

        // 9. Main Title: "WELCOME TO SUNSET" (Staggered Entrance at 0.12s)
        const float titleT = std::clamp((timer - 0.12f) / 0.45f, 0.0f, 1.0f);
        const float titleEase = 1.0f - powf(1.0f - titleT, 3.0f);
        const float titleAlpha = alpha * titleEase;
        const float titleSlideY = (1.0f - titleEase) * 12.0f * scale * popScale;

        const float titleFontSize = 38.0f * scale * popScale;
        const char* prefix = "WELCOME TO ";
        const char* brand = "SUNSET";

        const ImVec2 prefixSz = titleFont->CalcTextSizeA(titleFontSize, FLT_MAX, 0.0f, prefix);
        const ImVec2 brandSz = titleFont->CalcTextSizeA(titleFontSize, FLT_MAX, 0.0f, brand);
        const float totalWidth = prefixSz.x + brandSz.x;
        const float startX = animCenter.x - totalWidth * 0.5f;
        const float titleY = animCenter.y - 32.0f * scale * popScale + titleSlideY;

        // Drop shadow
        dl->AddText(titleFont, titleFontSize,
            ImVec2(startX + 1.5f, titleY + 1.5f),
            IM_COL32(0, 4, 12, static_cast<int>(180.0f * titleAlpha)), prefix);
        dl->AddText(titleFont, titleFontSize,
            ImVec2(startX + prefixSz.x + 1.5f, titleY + 1.5f),
            IM_COL32(0, 4, 12, static_cast<int>(180.0f * titleAlpha)), brand);

        // Clean luminous ice-white prefix
        dl->AddText(titleFont, titleFontSize,
            ImVec2(startX, titleY),
            IM_COL32(255, 244, 228, static_cast<int>(255.0f * titleAlpha)), prefix);

        // Smooth wave shimmer on "SUNSET"
        float curBrandX = startX + prefixSz.x;
        const size_t brandLen = strlen(brand);
        for (size_t c = 0; c < brandLen; ++c) {
            char ch[2] = { brand[c], '\0' };
            ImVec2 chSz = titleFont->CalcTextSizeA(titleFontSize, FLT_MAX, 0.0f, ch);

            float charPhase = timer * 2.8f - (float)c * 0.32f;
            float tCol = 0.5f + 0.5f * sinf(charPhase);

            int r = 255;
            int g = static_cast<int>(85.0f + 115.0f * tCol);
            int b = static_cast<int>(25.0f + 35.0f * tCol);

            dl->AddText(titleFont, titleFontSize,
                ImVec2(curBrandX, titleY),
                IM_COL32(r, g, b, static_cast<int>(255.0f * titleAlpha)), ch);

            curBrandX += chSz.x;
        }

        // 10. Minimalist Divider Line (Expands Outward from 0.22s to 0.65s)
        const float lineProgress = std::clamp((timer - 0.22f) / 0.43f, 0.0f, 1.0f);
        const float lineEase = 1.0f - powf(1.0f - lineProgress, 3.0f);
        const float lineWidth = 480.0f * scale * popScale * lineEase;

        if (lineWidth > 1.0f) {
            const float lineY = animCenter.y + 24.0f * scale * popScale;
            const float halfW = lineWidth * 0.5f;
            const ImVec2 lineL(animCenter.x - halfW, lineY);
            const ImVec2 lineR(animCenter.x + halfW, lineY);
            const ImVec2 lineC(animCenter.x, lineY);

            // Left half gradient: transparent -> cyan
            dl->AddRectFilledMultiColor(
                ImVec2(lineL.x, lineY - 0.5f), ImVec2(lineC.x, lineY + 0.5f),
                IM_COL32(255, 120, 30, 0),
                IM_COL32(255, 175, 85, static_cast<int>(170.0f * alpha)),
                IM_COL32(255, 175, 85, static_cast<int>(170.0f * alpha)),
                IM_COL32(255, 120, 30, 0)
            );

            // Right half gradient: cyan -> transparent
            dl->AddRectFilledMultiColor(
                ImVec2(lineC.x, lineY - 0.5f), ImVec2(lineR.x, lineY + 0.5f),
                IM_COL32(255, 175, 85, static_cast<int>(170.0f * alpha)),
                IM_COL32(255, 120, 30, 0),
                IM_COL32(255, 120, 30, 0),
                IM_COL32(255, 175, 85, static_cast<int>(170.0f * alpha))
            );
        }

        // 11. Subtitle: "Ride the Sunset." (Staggered Entrance at 0.32s)
        const float subProgress = std::clamp((timer - 0.32f) / 0.45f, 0.0f, 1.0f);
        const float subEase = 1.0f - powf(1.0f - subProgress, 3.0f);
        const float subSlideY = (1.0f - subEase) * 12.0f * scale * popScale;
        const float subAlpha = alpha * subEase;

        const char* subtitleText = "\"Ride the Sunset.\"";
        const float subFontSize = 17.5f * scale * popScale;
        const ImVec2 subSz = regularFont->CalcTextSizeA(subFontSize, FLT_MAX, 0.0f, subtitleText);
        const float subX = animCenter.x - subSz.x * 0.5f;
        const float subY = animCenter.y + 45.0f * scale * popScale + subSlideY;

        // Drop shadow
        dl->AddText(regularFont, subFontSize,
            ImVec2(subX + 1.2f, subY + 1.2f),
            IM_COL32(0, 5, 15, static_cast<int>(170.0f * subAlpha)), subtitleText);

        // Text in sophisticated ice-silver / muted cyan
        dl->AddText(regularFont, subFontSize,
            ImVec2(subX, subY),
            IM_COL32(255, 214, 178, static_cast<int>(230.0f * subAlpha)), subtitleText);

        // 12. Minimalist Skip Instruction Hint (Clean lowercase, subtle)
        if (timer > 0.8f) {
            const char* hintText = "press any key or click to continue";
            const float hintFontSize = 11.5f * scale * popScale;
            const float hintPulse = 0.5f + 0.5f * sinf(timer * 3.2f);
            const float hintAlpha = (std::min)((timer - 0.8f) / 0.4f, 1.0f) * (0.50f + 0.50f * hintPulse) * alpha;

            const ImVec2 hintSz = regularFont->CalcTextSizeA(hintFontSize, FLT_MAX, 0.0f, hintText);
            dl->AddText(regularFont, hintFontSize,
                ImVec2(animCenter.x - hintSz.x * 0.5f, animCenter.y + 98.0f * scale * popScale),
                IM_COL32(205, 140, 90, static_cast<int>(155.0f * hintAlpha)), hintText);
        }

        return true;
    }
}
