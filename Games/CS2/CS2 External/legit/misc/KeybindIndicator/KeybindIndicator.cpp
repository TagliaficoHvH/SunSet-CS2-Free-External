#include "KeybindIndicator.h"
#include "../../../ImGui/imgui.h"
#include "../../../cs/settings/Settings.h"
#include "../../../cs/settings/CheckboxKeybinds.h"
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <vector>
#include <unordered_set>

// ─── Helpers ─────────────────────────────────────────────────────────────────
static inline float KLerp(float a, float b, float t) { return a + (b - a) * t; }

static ImU32 ThemeCol(const ImVec4& c, float a = 1.0f) {
    return IM_COL32((int)(c.x * 255), (int)(c.y * 255), (int)(c.z * 255), (int)(c.w * a * 255));
}

// ─── Easing ───────────────────────────────────────────────────────────────────
static float EaseOutCubic(float t) { return 1.0f - powf(1.0f - t, 3.0f); }

// ─── Key name helper ─────────────────────────────────────────────────────────
static const char* KI_GetKeyName(ImGuiKey key)
{
    if (key == ImGuiKey_None) return "---";
    static char buf[8][16];
    static int  idx = 0;
    idx = (idx + 1) & 7;
    char* out = buf[idx];
    int vk = static_cast<int>(key);
    if (vk >= 0x41 && vk <= 0x5A) { out[0] = (char)vk; out[1] = '\0'; return out; }
    if (vk >= 0x30 && vk <= 0x39) { out[0] = (char)vk; out[1] = '\0'; return out; }
    if (vk >= VK_F1 && vk <= VK_F12) { sprintf_s(out, 16, "F%d", vk - VK_F1 + 1); return out; }
    switch (vk) {
    case VK_LBUTTON:  return "MB1";   case VK_RBUTTON:  return "MB2";
    case VK_MBUTTON:  return "MB3";   case VK_XBUTTON1: return "MB4";
    case VK_XBUTTON2: return "MB5";   case VK_SHIFT:    return "Shift";
    case VK_CONTROL:  return "Ctrl";  case VK_MENU:     return "Alt";
    case VK_LWIN:
    case VK_RWIN:     return "Win";   case VK_SPACE:    return "Space";
    case VK_CAPITAL:  return "Caps";  case VK_TAB:      return "Tab";
    case VK_RETURN:   return "Enter"; case VK_BACK:     return "Bksp";
    case VK_ESCAPE:   return "Esc";   case VK_INSERT:   return "Ins";
    case VK_DELETE:   return "Del";   case VK_HOME:     return "Home";
    case VK_END:      return "End";   case VK_PRIOR:    return "PgUp";
    case VK_NEXT:     return "PgDn";  case VK_LEFT:     return "Left";
    case VK_RIGHT:    return "Right"; case VK_UP:       return "Up";
    case VK_DOWN:     return "Down";
    case VK_NUMPAD0: return "N0"; case VK_NUMPAD1: return "N1";
    case VK_NUMPAD2: return "N2"; case VK_NUMPAD3: return "N3";
    case VK_NUMPAD4: return "N4"; case VK_NUMPAD5: return "N5";
    case VK_NUMPAD6: return "N6"; case VK_NUMPAD7: return "N7";
    case VK_NUMPAD8: return "N8"; case VK_NUMPAD9: return "N9";
    default: sprintf_s(out, 16, "0x%02X", vk); return out;
    }
}

// ─── Mode labels ─────────────────────────────────────────────────────────────
static const char* KI_ModeLabel(int mode)
{
    switch (mode) {
    case 0:  return "Hold";
    case 1:  return "Toggle";
    case 2:  return "Always";
    default: return "Hold";
    }
}

// ─── Entry definition ─────────────────────────────────────────────────────────
struct KI_Entry {
    const char* label;
    ImGuiKey    key;
    bool        active; // effective state from the registry (manual on && key/mode active)
    int         mode;   // 0=Hold, 1=Toggle, 2=Always
};

// ─── Per-entry animation state ────────────────────────────────────────────────
struct KI_EntryState {
    float alpha      = 0.0f;
    float slide      = 0.0f;   // 0→1 slide-in progress
    float dot        = 0.0f;   // 0=inactive gray, 1=active glow
    float flash      = 0.0f;   // activation flash overlay
    float badgeScale = 0.95f;  // key badge scale (animated)
    bool  prevActive = false;
};

// ─── Drawing sub-components ───────────────────────────────────────────────────

static void DrawStatusDot(ImDrawList* dl, ImVec2 center, float anim, float time, float dpi, ImU32 accentCol)
{
    float r = 4.0f * dpi;
    bool active = (anim > 0.01f);

    if (active) {
        float pulse = sinf(time * 2.5f) * 0.15f + 0.85f;
        float glowA = 0.10f * anim * pulse;

        for (int i = 3; i >= 1; --i) {
            float gr = r * 2.0f * (1.0f + i * 0.35f);
            int ga = (int)(glowA * 255.0f / i);
            dl->AddCircleFilled(center, gr, (accentCol & 0x00FFFFFF) | ((std::min)(ga, 255) << 24), 24);
        }

        int ca = (int)(anim * 255);
        dl->AddCircleFilled(center, r * 1.1f, (accentCol & 0x00FFFFFF) | (ca << 24), 16);
        dl->AddCircleFilled(center, r * 0.45f, IM_COL32(255, 255, 255, (int)(200 * anim * pulse)), 12);
    } else {
        dl->AddCircle(center, r * 0.9f, IM_COL32(68, 70, 88, 150), 12, 1.5f * dpi);
    }
}

static void DrawModeBadge(ImDrawList* dl, ImVec2 pos, const char* text, ImU32 bg, ImU32 fg, float dpi)
{
    ImFont* f = ImGui::GetFont();
    float fs = 9.0f * dpi;
    ImVec2 sz = f->CalcTextSizeA(fs, FLT_MAX, 0.0f, text);
    float padX = 4.0f * dpi, padY = 2.0f * dpi;
    float w = sz.x + padX * 2.0f, h = sz.y + padY * 2.0f;
    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), bg, 3.0f * dpi);
    dl->AddText(f, fs, ImVec2(pos.x + padX, pos.y + padY), fg, text);
}

static void DrawKeyBadge(ImDrawList* dl, ImVec2 pos, const char* text, float scale,
                         ImU32 bg, ImU32 borderCol, ImU32 fg, float dpi)
{
    ImFont* f = ImGui::GetFont();
    float fs = 10.0f * dpi;
    ImVec2 sz = f->CalcTextSizeA(fs, FLT_MAX, 0.0f, text);
    float padX = 8.0f * dpi, padY = 3.0f * dpi;
    float w = sz.x + padX * 2.0f, h = sz.y + padY * 2.0f;

    ImVec2 center(pos.x + w * 0.5f, pos.y + h * 0.5f);
    float sw = w * scale, sh = h * scale;
    ImVec2 p0(center.x - sw * 0.5f, center.y - sh * 0.5f);
    ImVec2 p1(center.x + sw * 0.5f, center.y + sh * 0.5f);

    dl->AddRectFilled(p0, p1, bg, 4.0f * dpi);
    dl->AddRect(p0, p1, borderCol, 4.0f * dpi, 0, 1.0f * dpi);
    dl->AddText(f, fs, ImVec2(center.x - sz.x * 0.5f, center.y - sz.y * 0.5f), fg, text);
}

// ─── Persistent state ─────────────────────────────────────────────────────────
static std::vector<KI_EntryState> s_kiState;
static float s_kiHeaderPulse = 0.0f;
static float s_kiAnimProgress = 0.0f;
static float s_kiCurrentH = 0.0f;
static bool  s_kiDragging = false;
static float s_kiDragOffX = 0.0f, s_kiDragOffY = 0.0f;

// ─── Main render function ─────────────────────────────────────────────────────
void RenderKeybindIndicator()
{
    if (!g_Settings.misc.keybindIndicator) return;

    ImDrawList* dl = ImGui::GetForegroundDrawList();
    if (!dl) return;
    ImFont* font = ImGui::GetFont();
    if (!font) return;

    float dt = (std::min)(ImGui::GetIO().DeltaTime, 0.05f);
    float dpi = ImGui::GetIO().DisplayFramebufferScale.x;
    if (dpi < 0.5f) dpi = 1.0f;

    const auto& theme = g_Settings.keybindTheme;

    // ── Build entry list from global checkbox keybind registry ────────────────
    auto IsImportantAlwaysFeature = [](const std::string& label) -> bool {
        static const std::unordered_set<std::string> important = {
            "Aimbot", "Triggerbot", "Semi-Rage"
        };
        return important.count(label) > 0;
    };

    std::vector<KI_Entry> entries;
    entries.reserve(g_CheckboxKeybindRegistry.All().size());

    for (const auto& [id, data] : g_CheckboxKeybindRegistry.All()) {
        // Show every feature that is manually enabled and has a keybind/mode set.
        // The active state only controls the glow/brightness of the entry.
        if (!data.enabled)
            continue;

        if (data.mode == 2) { // Always
            // Only show important features in Always mode.
            if (!IsImportantAlwaysFeature(data.label))
                continue;
        }
        else { // Hold (0) or Toggle (1)
            if (data.key == 0)
                continue;
        }

        entries.push_back({
            data.label.empty() ? "Feature" : data.label.c_str(),
            static_cast<ImGuiKey>(data.key),
            data.active,
            data.mode
        });
    }

    // Ensure persistent animation state matches the entry count
    if (static_cast<int>(s_kiState.size()) < static_cast<int>(entries.size()))
        s_kiState.resize(entries.size());

    // ── Layout constants ──────────────────────────────────────────────────────
    const float WIN_W = 250.0f * dpi;
    const float HEADER_H = 36.0f * dpi;
    const float SEP_H = 1.0f * dpi;
    const float ROW_H = 34.0f * dpi;
    const float PAD_X = 14.0f * dpi;
    const float PAD_V = 8.0f * dpi;
    const float CORNER_R = 10.0f * dpi;
    const float ACCENT_BAR_W = 3.0f * dpi;

    // ── Count visible entries for layout ──────────────────────────────────────
    int visibleCount = static_cast<int>(entries.size());

    float contentH = (visibleCount > 0)
        ? PAD_V + (float)visibleCount * ROW_H + PAD_V
        : PAD_V + 18.0f * dpi + PAD_V;

    float targetH = HEADER_H + SEP_H + contentH;

    // ── Window entry animation (cubic ease) ───────────────────────────────────
    s_kiAnimProgress = (std::min)(1.0f, s_kiAnimProgress + dt * 3.0f);
    float ease = EaseOutCubic(s_kiAnimProgress);
    float winAlpha = ease;
    if (winAlpha < 0.01f) return;

    // ── Height animation ──────────────────────────────────────────────────────
    s_kiCurrentH = KLerp(s_kiCurrentH, targetH, (std::min)(dt * 8.0f, 1.0f));
    if (fabsf(s_kiCurrentH - targetH) < 0.5f) s_kiCurrentH = targetH;

    // ── Position ───────────────────────────────────────────────────────────────
    ImVec2 ss = ImGui::GetIO().DisplaySize;
    float& posX = g_Settings.keybindPos.x;
    float& posY = g_Settings.keybindPos.y;
    if (posX <= 0.0f && posY <= 0.0f) {
        posX = ss.x - 20.0f * dpi - WIN_W;
        posY = 150.0f * dpi;
    }

    ImVec2 pos(posX, posY);
    ImVec2 end(pos.x + WIN_W, pos.y + s_kiCurrentH);

    // ── Drag logic ────────────────────────────────────────────────────────────
    ImGuiIO& io = ImGui::GetIO();
    ImVec2 mouse = io.MousePos;
    bool hovered = (mouse.x >= pos.x && mouse.x <= end.x &&
                    mouse.y >= pos.y && mouse.y <= end.y);

    if (!s_kiDragging && hovered && io.MouseDown[0]) {
        s_kiDragging = true;
        s_kiDragOffX = mouse.x - pos.x;
        s_kiDragOffY = mouse.y - pos.y;
    }
    if (s_kiDragging) {
        if (io.MouseDown[0]) {
            posX = mouse.x - s_kiDragOffX;
            posY = mouse.y - s_kiDragOffY;
            pos.x = posX; pos.y = posY;
            end.x = pos.x + WIN_W; end.y = pos.y + s_kiCurrentH;
        } else {
            s_kiDragging = false;
        }
    }

    // ── Slide-offset for window entry ─────────────────────────────────────────
    float slideOff = (1.0f - ease) * 40.0f * dpi;
    pos.x += slideOff; end.x += slideOff;

    // ── Pre-compute theme colours ─────────────────────────────────────────────
    ImU32 colBg        = ThemeCol(theme.background, winAlpha);
    ImU32 colAccent    = ThemeCol(theme.accent, winAlpha * 0.85f);
    ImU32 colGlow      = ThemeCol(theme.glow, winAlpha);
    ImU32 colPrimary   = ThemeCol(theme.textPrimary, winAlpha);
    ImU32 colSecondary = ThemeCol(theme.textSecondary, winAlpha);
    ImU32 colBorder    = ThemeCol(theme.border, winAlpha);
    // ── Shadow ────────────────────────────────────────────────────────────────
    for (int i = 4; i >= 1; --i) {
        float off = i * 2.5f * dpi;
        int sa = (int)(18 * winAlpha * (1.0f - i * 0.12f));
        dl->AddRectFilled(ImVec2(pos.x + off, pos.y + off),
                          ImVec2(end.x + off, end.y + off),
                          IM_COL32(0, 0, 0, sa), CORNER_R + 1.0f);
    }

    // ── Background ────────────────────────────────────────────────────────────
    dl->AddRectFilled(pos, end, colBg, CORNER_R);
    dl->AddRect(pos, end, colBorder, CORNER_R, ImDrawFlags_RoundCornersAll, 1.0f * dpi);

    // ── Accent bar (bottom) ───────────────────────────────────────────────────
    float abY = end.y - 8.0f * dpi - ACCENT_BAR_W;
    float abX = pos.x + 12.0f * dpi;
    float abW = WIN_W - 24.0f * dpi;
    dl->AddRectFilled(ImVec2(abX, abY), ImVec2(abX + abW, abY + ACCENT_BAR_W),
                      colAccent, 2.0f * dpi);
    // glow behind accent bar
    dl->AddRectFilled(ImVec2(abX - 2.0f * dpi, abY - 2.0f * dpi),
                      ImVec2(abX + abW + 2.0f * dpi, abY + ACCENT_BAR_W + 2.0f * dpi),
                      ThemeCol(theme.glow, winAlpha * 0.15f), 4.0f * dpi);

    // ── Update per-entry animations ───────────────────────────────────────────
    s_kiHeaderPulse += dt * 1.8f;
    float time = (float)ImGui::GetTime();

    for (int i = 0; i < static_cast<int>(entries.size()); i++) {
        auto& st = s_kiState[i];

        st.alpha = KLerp(st.alpha, 1.0f, (std::min)(dt * 6.0f, 1.0f));
        st.slide = KLerp(st.slide, 1.0f, (std::min)(dt * 5.0f, 1.0f));

        // The registry already computed the effective active state for us.
        bool isActive = entries[i].active;

        if (isActive && !st.prevActive)
            st.flash = 1.0f;
        st.prevActive = isActive;

        st.flash = KLerp(st.flash, 0.0f, (std::min)(dt * 8.0f, 1.0f));
        st.dot   = KLerp(st.dot, isActive ? 1.0f : 0.0f, (std::min)(dt * 14.0f, 1.0f));
        st.badgeScale = KLerp(st.badgeScale, isActive ? 1.0f : 0.95f, (std::min)(dt * 10.0f, 1.0f));
    }

    // ── Header ────────────────────────────────────────────────────────────────
    dl->AddRectFilled(pos, ImVec2(end.x, pos.y + HEADER_H), colBg, CORNER_R, ImDrawFlags_RoundCornersTop);

    // Header: glowing icon (left)
    float iconCX = pos.x + PAD_X + 6.0f * dpi;
    float iconCY = pos.y + HEADER_H * 0.5f;
    float iconPulse = sinf(s_kiHeaderPulse) * 0.3f + 0.7f;

    dl->AddCircleFilled(ImVec2(iconCX, iconCY), 10.0f * dpi,
                        ThemeCol(theme.glow, winAlpha * iconPulse * 0.4f), 20);
    dl->AddCircleFilled(ImVec2(iconCX, iconCY), 6.5f * dpi * iconPulse, colAccent, 16);
    dl->AddCircleFilled(ImVec2(iconCX, iconCY), 3.0f * dpi,
                        IM_COL32(255, 255, 255, (int)(200 * winAlpha * iconPulse)), 12);

    // Header: title "KEYBINDS"
    const char* title = "KEYBINDS";
    float titleFS = 13.0f * dpi;
    ImVec2 titleSz = font->CalcTextSizeA(titleFS, FLT_MAX, 0.0f, title);
    float titleX = iconCX + 12.0f * dpi;
    float titleY = pos.y + (HEADER_H - titleSz.y) * 0.5f;
    dl->AddText(font, titleFS, ImVec2(titleX + 1, titleY + 1),
                IM_COL32(0, 0, 0, (int)(70 * winAlpha)), title);
    dl->AddText(font, titleFS, ImVec2(titleX, titleY), colPrimary, title);

    // Header: three dots (right side, menu decoration)
    float dotsX = end.x - PAD_X - 2.0f * dpi;
    float dotsY = pos.y + HEADER_H * 0.5f;
    float dotSpacing = 4.5f * dpi;
    float dotR = 1.5f * dpi;
    ImU32 dotCol = IM_COL32(120, 122, 140, (int)(140 * winAlpha));
    dl->AddCircleFilled(ImVec2(dotsX - dotSpacing, dotsY), dotR, dotCol, 8);
    dl->AddCircleFilled(ImVec2(dotsX, dotsY), dotR, dotCol, 8);
    dl->AddCircleFilled(ImVec2(dotsX + dotSpacing, dotsY), dotR, dotCol, 8);

    // ── Separator line ─────────────────────────────────────────────────────────
    float sepY = pos.y + HEADER_H;
    dl->AddRectFilled(ImVec2(pos.x + PAD_X, sepY), ImVec2(end.x - PAD_X, sepY + SEP_H), colBorder, 0);

    // ── Rows ───────────────────────────────────────────────────────────────────
    float rowY = sepY + SEP_H + PAD_V;
    int rowIdx = 0;

    if (visibleCount == 0) {
        const char* emptyMsg = "No keybinds configured";
        ImVec2 emptySz = font->CalcTextSizeA(10.0f * dpi, FLT_MAX, 0.0f, emptyMsg);
        dl->AddText(font, 10.0f * dpi,
                    ImVec2(pos.x + (WIN_W - emptySz.x) * 0.5f, rowY),
                    colSecondary, emptyMsg);
    }

    for (int i = 0; i < static_cast<int>(entries.size()); i++) {
        const auto& st = s_kiState[i];
        float a = st.alpha * winAlpha;
        if (a < 0.005f) { rowY += ROW_H; rowIdx++; continue; }

        float rowX0 = pos.x + 4.0f * dpi;
        float rowX1 = end.x - 4.0f * dpi;
        float rowY0 = rowY;
        float rowY1 = rowY + ROW_H;

        // ── Slide-from-left per row ───────────────────────────────────────────
        float slideEase = EaseOutCubic(st.slide);
        float rowSlideOff = (1.0f - slideEase) * 20.0f * dpi;

        // ── Row hover highlight ───────────────────────────────────────────────
        if (mouse.x >= rowX0 && mouse.x <= rowX1 && mouse.y >= rowY0 && mouse.y <= rowY1)
            dl->AddRectFilled(ImVec2(rowX0, rowY0), ImVec2(rowX1, rowY1),
                              IM_COL32(255, 255, 255, (int)(7 * a)), 4.0f * dpi);

        // ── Flash overlay on activation ───────────────────────────────────────
        if (st.flash > 0.01f)
            dl->AddRectFilled(ImVec2(rowX0, rowY0), ImVec2(rowX1, rowY1),
                              ThemeCol(theme.accent, st.flash * 0.07f), 4.0f * dpi);

        // ── Status dot ────────────────────────────────────────────────────────
        float dotCX = pos.x + PAD_X + 6.0f * dpi + rowSlideOff;
        float dotCY = rowY0 + ROW_H * 0.5f;
        DrawStatusDot(dl, ImVec2(dotCX, dotCY), st.dot, time, dpi, colAccent);

        // ── Feature label ─────────────────────────────────────────────────────
        float labelFS = 14.0f * dpi;
        float labelX = dotCX + 14.0f * dpi;
        ImVec2 labelSz = font->CalcTextSizeA(labelFS, FLT_MAX, 0.0f, entries[i].label);
        float labelY = rowY0 + (ROW_H - labelSz.y) * 0.5f;

        // Smooth transition between inactive and active text colour
        ImU32 labelCol = IM_COL32(
            (int)(KLerp(theme.textSecondary.x * 255, theme.textPrimary.x * 255, st.dot)),
            (int)(KLerp(theme.textSecondary.y * 255, theme.textPrimary.y * 255, st.dot)),
            (int)(KLerp(theme.textSecondary.z * 255, theme.textPrimary.z * 255, st.dot)),
            (int)(a * 255)
        );
        dl->AddText(font, labelFS, ImVec2(labelX + 1, labelY + 1),
                    IM_COL32(0, 0, 0, (int)(70 * a)), entries[i].label);
        dl->AddText(font, labelFS, ImVec2(labelX, labelY), labelCol, entries[i].label);

        // ── Mode badge (right of label) ───────────────────────────────────────
        const char* modeStr = KI_ModeLabel(entries[i].mode);
        float modeFS = 10.0f * dpi;
        ImVec2 modeSz = font->CalcTextSizeA(modeFS, FLT_MAX, 0.0f, modeStr);
        float modeBX = labelX + labelSz.x + 6.0f * dpi;
        float modeBY = rowY0 + (ROW_H - (modeSz.y + 4.0f * dpi)) * 0.5f;

        ImU32 modeBg, modeFg;
        switch (entries[i].mode) {
        case 0: // Hold – accent blue
            modeBg = IM_COL32(
                (int)(theme.accent.x * 255 * 0.15f),
                (int)(theme.accent.y * 255 * 0.15f),
                (int)(theme.accent.z * 255 * 0.15f),
                (int)((130 + st.dot * 60) * a)
            );
            modeFg = IM_COL32(
                (int)(theme.accent.x * 255 * KLerp(0.50f, 1.0f, st.dot)),
                (int)(theme.accent.y * 255 * KLerp(0.50f, 1.0f, st.dot)),
                (int)(theme.accent.z * 255 * KLerp(0.50f, 1.0f, st.dot)),
                (int)(220 * a)
            );
            break;
        case 1: // Toggle – amber
            modeBg = IM_COL32(90, 60, 15, (int)((130 + st.dot * 60) * a));
            modeFg = IM_COL32(220, 160, 40, (int)((180 + st.dot * 60) * a));
            break;
        case 2: // Always – green
        default:
            modeBg = IM_COL32(30, 90, 50, (int)((130 + st.dot * 60) * a));
            modeFg = IM_COL32(80, 210, 120, (int)((180 + st.dot * 60) * a));
            break;
        }
        DrawModeBadge(dl, ImVec2(modeBX, modeBY), modeStr, modeBg, modeFg, dpi);

        // ── Key badge (right side) ────────────────────────────────────────────
        const char* keyName = KI_GetKeyName(entries[i].key);
        float keyFS = 12.0f * dpi;
        ImVec2 keySz = font->CalcTextSizeA(keyFS, FLT_MAX, 0.0f, keyName);
        float kpX = 8.0f * dpi, kpY = 3.0f * dpi;
        float kW = keySz.x + kpX * 2.0f, kH = keySz.y + kpY * 2.0f;
        float kbX = end.x - PAD_X - kW;
        float kbY = rowY0 + (ROW_H - kH) * 0.5f;

        ImU32 keyBg = IM_COL32(
            (int)(theme.accent.x * 255 * KLerp(0.10f, 0.28f, st.dot)),
            (int)(theme.accent.y * 255 * KLerp(0.10f, 0.28f, st.dot)),
            (int)(theme.accent.z * 255 * KLerp(0.10f, 0.28f, st.dot)),
            (int)(KLerp(180.0f, 220.0f, st.dot) * a)
        );
        ImU32 keyBorder = IM_COL32(
            (int)(theme.accent.x * 255 * KLerp(0.12f, 0.45f, st.dot)),
            (int)(theme.accent.y * 255 * KLerp(0.12f, 0.45f, st.dot)),
            (int)(theme.accent.z * 255 * KLerp(0.12f, 0.45f, st.dot)),
            (int)(a * 255)
        );
        ImU32 keyFg = IM_COL32(
            (int)(theme.accent.x * 255 * KLerp(0.50f, 1.0f, st.dot)),
            (int)(theme.accent.y * 255 * KLerp(0.50f, 1.0f, st.dot)),
            (int)(theme.accent.z * 255 * KLerp(0.50f, 1.0f, st.dot)),
            (int)(255 * a)
        );
        DrawKeyBadge(dl, ImVec2(kbX, kbY), keyName, st.badgeScale, keyBg, keyBorder, keyFg, dpi);

        // ── Row separator (skip last) ─────────────────────────────────────────
        if (rowIdx < visibleCount - 1)
            dl->AddLine(ImVec2(pos.x + PAD_X * 2, rowY1),
                        ImVec2(end.x - PAD_X * 2, rowY1),
                        IM_COL32(38, 40, 52, (int)(80 * a)));

        rowY += ROW_H;
        rowIdx++;
    }
}
