#pragma once
#include "../../ImGui/imgui.h"
#include "../../ImGui/imgui_internal.h"
#include <string>

namespace Theme
{
    // ====================== DEFAULT THEME 1: SUNSET ======================
    namespace DeepBlue
    {
        constexpr ImVec4 WindowBg = ImVec4(14 / 255.0f, 9 / 255.0f, 12 / 255.0f, 240 / 255.0f);
        constexpr ImVec4 PopupBg = ImVec4(0.10f, 0.05f, 0.07f, 1.00f);
        constexpr ImVec4 Border = ImVec4(0.45f, 0.18f, 0.12f, 0.5f);
        constexpr ImVec4 SidebarBg = ImVec4(0.10f, 0.06f, 0.08f, 0.80f);
        constexpr ImVec4 MainContentBg = ImVec4(0.05f, 0.03f, 0.04f, 0.00f);
        constexpr ImVec4 CardBg = ImVec4(0.11f, 0.07f, 0.09f, 0.80f);
        constexpr ImVec4 FrameBg = ImVec4(70 / 255.0f, 28 / 255.0f, 10 / 255.0f, 191 / 255.0f);
        constexpr ImVec4 Header = ImVec4(120 / 255.0f, 45 / 255.0f, 12 / 255.0f, 64 / 255.0f);
        constexpr ImVec4 Button = ImVec4(170 / 255.0f, 70 / 255.0f, 15 / 255.0f, 255 / 255.0f);
        constexpr ImVec4 ButtonHovered = ImVec4(255 / 255.0f, 130 / 255.0f, 30 / 255.0f, 230 / 255.0f);
        constexpr ImVec4 ButtonActive = ImVec4(255 / 255.0f, 130 / 255.0f, 30 / 255.0f, 153 / 255.0f);
        constexpr ImVec4 Text = ImVec4(0.95f, 0.96f, 0.98f, 1.00f);
        constexpr ImVec4 Accent = ImVec4(255 / 255.0f, 140 / 255.0f, 40 / 255.0f, 255 / 255.0f);
        constexpr ImVec4 DarkButton = ImVec4(0.08f, 0.08f, 0.12f, 1.00f);
        constexpr ImVec4 Placeholder = ImVec4(0.78f, 0.78f, 0.82f, 1.00f);
    }

    // ====================== DEFAULT THEME 2: DUSK ======================
    namespace DarkPurple
    {
        constexpr ImVec4 WindowBg = ImVec4(0.05f, 0.02f, 0.08f, 1.00f);
        constexpr ImVec4 PopupBg = ImVec4(0.10f, 0.05f, 0.07f, 1.00f);
        constexpr ImVec4 Border = ImVec4(0.40f, 0.15f, 0.25f, 0.50f);
        constexpr ImVec4 SidebarBg = ImVec4(0.08f, 0.04f, 0.10f, 1.00f);
        constexpr ImVec4 MainContentBg = ImVec4(0.05f, 0.03f, 0.06f, 0.00f);
        constexpr ImVec4 CardBg = ImVec4(0.14f, 0.07f, 0.12f, 0.40f);
        constexpr ImVec4 FrameBg = ImVec4(0.16f, 0.07f, 0.12f, 1.00f);
        constexpr ImVec4 Header = ImVec4(0.85f, 0.30f, 0.45f, 1.00f);
        constexpr ImVec4 Button = ImVec4(0.55f, 0.20f, 0.35f, 1.00f);
        constexpr ImVec4 ButtonHovered = ImVec4(0.85f, 0.30f, 0.45f, 1.00f);
        constexpr ImVec4 ButtonActive = ImVec4(0.45f, 0.15f, 0.28f, 1.00f);
        constexpr ImVec4 Text = ImVec4(0.90f, 0.88f, 0.92f, 1.00f);
        constexpr ImVec4 Accent = ImVec4(0.90f, 0.35f, 0.45f, 1.00f);
        constexpr ImVec4 DarkButton = ImVec4(0.08f, 0.08f, 0.12f, 1.00f);
        constexpr ImVec4 Placeholder = ImVec4(0.78f, 0.78f, 0.82f, 1.00f);
    }

    // ====================== CS2-EXCLUSIVE EXTRAS FOR DEEP BLUE ======================
    struct DeepBlueExtras
    {
        static constexpr ImVec4 ShellTop = ImVec4(8 / 255.0f, 5 / 255.0f, 10 / 255.0f, 1.0f);
        static constexpr ImVec4 ShellBottom = ImVec4(20 / 255.0f, 9 / 255.0f, 15 / 255.0f, 1.0f);
        static constexpr ImVec4 Background = ImVec4(13 / 255.0f, 8 / 255.0f, 11 / 255.0f, 236 / 255.0f);
        static constexpr ImVec4 TabInactive = ImVec4(0.20f, 0.08f, 0.06f, 0.35f);
        static constexpr ImVec4 TabHovered = ImVec4(0.30f, 0.12f, 0.07f, 0.55f);
        static constexpr ImVec4 TabActive = ImVec4(0.38f, 0.16f, 0.08f, 0.75f);
        static constexpr ImVec4 FrameBackground = ImVec4(0.12f, 0.05f, 0.03f, 0.42f);
        static constexpr ImVec4 FrameHover = ImVec4(0.28f, 0.12f, 0.05f, 0.55f);
        static constexpr ImVec4 CheckboxActive = ImVec4(255 / 255.0f, 140 / 255.0f, 40 / 255.0f, 255 / 255.0f);
        static constexpr ImVec4 AccentBlue = ImVec4(255 / 255.0f, 120 / 255.0f, 30 / 255.0f, 1.0f);
        static constexpr ImVec4 AccentCyan = ImVec4(255 / 255.0f, 170 / 255.0f, 60 / 255.0f, 1.0f);
        static constexpr ImVec4 AccentPurple = ImVec4(210 / 255.0f, 60 / 255.0f, 110 / 255.0f, 1.0f);
        static constexpr ImVec4 AccentSecondary = ImVec4(200 / 255.0f, 170 / 255.0f, 150 / 255.0f, 1.0f);
        static constexpr ImVec4 WatermarkText = ImVec4(255 / 255.0f, 140 / 255.0f, 40 / 255.0f, 1.0f);
        static constexpr ImVec4 WatermarkBackground = ImVec4(10 / 255.0f, 6 / 255.0f, 9 / 255.0f, 0.90f);
    };

    // ====================== CS2-EXCLUSIVE EXTRAS FOR DARK PURPLE ======================
    struct DarkPurpleExtras
    {
        static constexpr ImVec4 ShellTop = ImVec4(18 / 255.0f, 6 / 255.0f, 14 / 255.0f, 1.0f);
        static constexpr ImVec4 ShellBottom = ImVec4(30 / 255.0f, 10 / 255.0f, 20 / 255.0f, 1.0f);
        static constexpr ImVec4 Background = ImVec4(16 / 255.0f, 7 / 255.0f, 13 / 255.0f, 236 / 255.0f);
        static constexpr ImVec4 TabInactive = ImVec4(0.18f, 0.07f, 0.14f, 0.35f);
        static constexpr ImVec4 TabHovered = ImVec4(0.25f, 0.10f, 0.18f, 0.55f);
        static constexpr ImVec4 TabActive = ImVec4(0.32f, 0.13f, 0.22f, 0.75f);
        static constexpr ImVec4 FrameBackground = ImVec4(0.12f, 0.06f, 0.10f, 0.42f);
        static constexpr ImVec4 FrameHover = ImVec4(0.24f, 0.10f, 0.18f, 0.55f);
        static constexpr ImVec4 CheckboxActive = ImVec4(230 / 255.0f, 80 / 255.0f, 120 / 255.0f, 255 / 255.0f);
        static constexpr ImVec4 AccentBlue = ImVec4(230 / 255.0f, 90 / 255.0f, 130 / 255.0f, 1.0f);
        static constexpr ImVec4 AccentCyan = ImVec4(255 / 255.0f, 140 / 255.0f, 60 / 255.0f, 1.0f);
        static constexpr ImVec4 AccentPurple = ImVec4(180 / 255.0f, 60 / 255.0f, 160 / 255.0f, 1.0f);
        static constexpr ImVec4 AccentSecondary = ImVec4(200 / 255.0f, 160 / 255.0f, 190 / 255.0f, 1.0f);
        static constexpr ImVec4 WatermarkText = ImVec4(230 / 255.0f, 90 / 255.0f, 130 / 255.0f, 1.0f);
        static constexpr ImVec4 WatermarkBackground = ImVec4(14 / 255.0f, 6 / 255.0f, 12 / 255.0f, 0.90f);
    };

    namespace Defaults = DeepBlue;

    // ====================== SHARED COLORS (15 colors, same as loader) ======================
    extern ImVec4 WindowBg;
    extern ImVec4 PopupBg;
    extern ImVec4 Border;
    extern ImVec4 SidebarBg;
    extern ImVec4 MainContentBg;
    extern ImVec4 CardBg;
    extern ImVec4 FrameBg;
    extern ImVec4 Header;
    extern ImVec4 Button;
    extern ImVec4 ButtonHovered;
    extern ImVec4 ButtonActive;
    extern ImVec4 Text;
    extern ImVec4 Accent;
    extern ImVec4 DarkButton;
    extern ImVec4 Placeholder;

    // ====================== CS2-EXCLUSIVE COLORS ======================
    extern ImVec4 ShellTop;
    extern ImVec4 ShellBottom;
    extern ImVec4 Background;
    extern ImVec4 TabInactive;
    extern ImVec4 TabHovered;
    extern ImVec4 TabActive;
    extern ImVec4 FrameBackground;
    extern ImVec4 FrameHover;
    extern ImVec4 CheckboxActive;
    extern ImVec4 AccentBlue;
    extern ImVec4 AccentCyan;
    extern ImVec4 AccentPurple;
    extern ImVec4 AccentSecondary;
    extern ImVec4 WatermarkText;
    extern ImVec4 WatermarkBackground;

    // ====================== CORE FUNCTIONS ======================
    void FixZero(ImVec4& c);
    void ApplyTheme();
    void ResetToDefault();
    void SaveLastUsedTheme(int themeIndex);
    int LoadLastUsedTheme();
    void LoadLastThemeOrDefault();

    // ====================== PRESET STRUCTURE (same binary format as loader) ======================
    struct ThemePreset {
        char Name[64] = "";
        ImVec4 Colors[15] = {};
        bool Valid = false;
    };

    // ====================== PRESET MANAGEMENT ======================
    bool LoadPresets(ThemePreset presets[10], int& outCount);
    bool SavePreset(int slot, const char* name, const ImVec4 colors[15]);
    bool DeletePreset(int slot);
    void ApplyPreset(int slot, const ThemePreset& preset);
    void GetCurrentColors(ImVec4 colors[15]);

    // ====================== CS2-EXCLUSIVE EXTRAS ======================
    // Save/load CS2-exclusive colors to separate JSON file
    bool SaveExtras(int themeSlot);
    bool LoadExtras(int themeSlot);
    void ApplyExtras();
    void ResetExtrasToDefault();
    void GetCurrentExtras(ImVec4 colors[19]); // 19 exclusive colors
}
