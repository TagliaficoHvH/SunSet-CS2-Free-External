#include "Theme.h"
#include "Settings.h"
#include "../json.hpp"
#include <algorithm>
#include <fstream>
#include <cstdio>
#define NOMINMAX
#include <Windows.h>
#include <shlobj.h>

static const char* GetThemesPath()
{
    static char s_path[MAX_PATH] = {};
    if (s_path[0] != '\0') return s_path;
    char appdata[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathA(nullptr, CSIDL_APPDATA, nullptr, 0, appdata)))
    {
        snprintf(s_path, sizeof(s_path), "%s\\SunSet\\Loader", appdata);
        CreateDirectoryA(s_path, nullptr);
        strncat_s(s_path, "\\themes.dat", sizeof(s_path) - strlen(s_path) - 1);
    }
    else
    {
        strcpy_s(s_path, "themes.dat");
    }
    return s_path;
}

static const char* GetLastThemePath()
{
    static char s_lt[MAX_PATH] = {};
    if (s_lt[0] != '\0') return s_lt;
    const char* tp = GetThemesPath();
    strncpy_s(s_lt, tp, sizeof(s_lt) - 1);
    char* sep = strrchr(s_lt, '\\');
    if (!sep) sep = strrchr(s_lt, '/');
    if (sep) *(sep + 1) = '\0';
    strncat_s(s_lt, "last_theme.dat", sizeof(s_lt) - strlen(s_lt) - 1);
    return s_lt;
}

static const char* GetExtrasPath()
{
    static char s_path[MAX_PATH] = {};
    if (s_path[0] != '\0') return s_path;
    char appdata[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathA(nullptr, CSIDL_APPDATA, nullptr, 0, appdata)))
    {
        snprintf(s_path, sizeof(s_path), "%s\\SunSet\\Loader", appdata);
        CreateDirectoryA(s_path, nullptr);
        strncat_s(s_path, "\\cs2_theme_extras.json", sizeof(s_path) - strlen(s_path) - 1);
    }
    else
    {
        strcpy_s(s_path, "cs2_theme_extras.json");
    }
    return s_path;
}

namespace Theme
{
    // ====================== SHARED COLORS ======================
    ImVec4 WindowBg = Defaults::WindowBg;
    ImVec4 PopupBg = Defaults::PopupBg;
    ImVec4 Border = Defaults::Border;
    ImVec4 SidebarBg = Defaults::SidebarBg;
    ImVec4 MainContentBg = Defaults::MainContentBg;
    ImVec4 CardBg = Defaults::CardBg;
    ImVec4 FrameBg = Defaults::FrameBg;
    ImVec4 Header = Defaults::Header;
    ImVec4 Button = Defaults::Button;
    ImVec4 ButtonHovered = Defaults::ButtonHovered;
    ImVec4 ButtonActive = Defaults::ButtonActive;
    ImVec4 Text = Defaults::Text;
    ImVec4 Accent = Defaults::Accent;
    ImVec4 DarkButton = Defaults::DarkButton;
    ImVec4 Placeholder = Defaults::Placeholder;

    // ====================== CS2-EXCLUSIVE COLORS ======================
    ImVec4 ShellTop{ 8 / 255.0f, 5 / 255.0f, 10 / 255.0f, 1.0f };
    ImVec4 ShellBottom{ 20 / 255.0f, 9 / 255.0f, 15 / 255.0f, 1.0f };
    ImVec4 Background{ 13 / 255.0f, 8 / 255.0f, 11 / 255.0f, 236 / 255.0f };
    ImVec4 TabInactive{ 0.20f, 0.08f, 0.06f, 0.35f };
    ImVec4 TabHovered{ 0.30f, 0.12f, 0.07f, 0.55f };
    ImVec4 TabActive{ 0.38f, 0.16f, 0.08f, 0.75f };
    ImVec4 FrameBackground{ 0.12f, 0.05f, 0.03f, 0.42f };
    ImVec4 FrameHover{ 0.28f, 0.12f, 0.05f, 0.55f };
    ImVec4 CheckboxActive{ 255 / 255.0f, 140 / 255.0f, 40 / 255.0f, 255 / 255.0f };
    ImVec4 AccentBlue{ 255 / 255.0f, 120 / 255.0f, 30 / 255.0f, 1.0f };
    ImVec4 AccentCyan{ 255 / 255.0f, 170 / 255.0f, 60 / 255.0f, 1.0f };
    ImVec4 AccentPurple{ 210 / 255.0f, 60 / 255.0f, 110 / 255.0f, 1.0f };
    ImVec4 AccentSecondary{ 200 / 255.0f, 170 / 255.0f, 150 / 255.0f, 1.0f };
    ImVec4 WatermarkText{ 255 / 255.0f, 140 / 255.0f, 40 / 255.0f, 1.0f };
    ImVec4 WatermarkBackground{ 10 / 255.0f, 6 / 255.0f, 9 / 255.0f, 0.90f };

    void FixZero(ImVec4& c)
    {
        constexpr float minValue = 0.01f;
        c.x = (std::max)(c.x, minValue);
        c.y = (std::max)(c.y, minValue);
        c.z = (std::max)(c.z, minValue);
        c.w = (std::max)(c.w, minValue);
    }

    void ApplyTheme()
    {
        ImGuiStyle& style = ImGui::GetStyle();

        auto SafeColor = [](const ImVec4& c) -> ImVec4 {
            constexpr float minValue = 0.05f;
            return ImVec4((std::max)(c.x, minValue), (std::max)(c.y, minValue), (std::max)(c.z, minValue), c.w);
        };

        auto Highlight = [&](const ImVec4& c, float m, float add) -> ImVec4 {
            auto Clamp = [](float v, float lo, float hi) { return (std::max)(lo, (std::min)(v, hi)); };
            return ImVec4(
                Clamp(c.x * m + add, 0.05f, 1.0f),
                Clamp(c.y * m + add, 0.05f, 1.0f),
                Clamp(c.z * m + add, 0.05f, 1.0f), c.w);
        };

        // Structural colors - fixed transparent values for custom-drawn UI
        style.Colors[ImGuiCol_WindowBg] = ImVec4(0.f, 0.f, 0.f, 0.f);
        style.Colors[ImGuiCol_ChildBg] = ImVec4(0.02f, 0.03f, 0.06f, 0.50f);
        style.Colors[ImGuiCol_PopupBg] = ImVec4(0.06f, 0.08f, 0.13f, 0.98f);
        style.Colors[ImGuiCol_Border] = ImVec4(0.18f, 0.22f, 0.32f, 0.45f);
        style.Colors[ImGuiCol_BorderShadow] = ImVec4(0.f, 0.f, 0.f, 0.f);

        // Widget colors - from Theme
        style.Colors[ImGuiCol_Text] = SafeColor(Text);
        style.Colors[ImGuiCol_TextDisabled] = ImVec4(0.40f, 0.45f, 0.55f, 1.0f);
        style.Colors[ImGuiCol_Button] = SafeColor(Button);
        style.Colors[ImGuiCol_ButtonHovered] = SafeColor(ButtonHovered);
        style.Colors[ImGuiCol_ButtonActive] = SafeColor(ButtonActive);
        style.Colors[ImGuiCol_FrameBg] = SafeColor(FrameBg);
        style.Colors[ImGuiCol_FrameBgHovered] = Highlight(FrameBg, 1.2f, 0.15f);
        style.Colors[ImGuiCol_FrameBgActive] = Highlight(FrameBg, 1.4f, 0.25f);
        style.Colors[ImGuiCol_Header] = SafeColor(Header);
        style.Colors[ImGuiCol_HeaderHovered] = Highlight(Header, 1.2f, 0.15f);
        style.Colors[ImGuiCol_HeaderActive] = Highlight(Header, 1.4f, 0.25f);
        style.Colors[ImGuiCol_CheckMark] = SafeColor(Accent);
        style.Colors[ImGuiCol_SliderGrab] = SafeColor(Accent);
        style.Colors[ImGuiCol_SliderGrabActive] = Highlight(Accent, 1.2f, 0.10f);
        style.Colors[ImGuiCol_Separator] = SafeColor(Border);
        style.Colors[ImGuiCol_SeparatorHovered] = Highlight(Border, 1.2f, 0.20f);
        style.Colors[ImGuiCol_SeparatorActive] = SafeColor(Accent);
        style.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0.04f, 0.06f, 0.09f, 0.15f);
        style.Colors[ImGuiCol_ScrollbarGrab] = SafeColor(Accent);
        style.Colors[ImGuiCol_ScrollbarGrabHovered] = Highlight(Accent, 1.2f, 0.15f);
        style.Colors[ImGuiCol_ScrollbarGrabActive] = Highlight(Accent, 1.4f, 0.25f);

        // Style sizes (unscaled - scaling is applied by ImGuiHelpers::ApplyStyle)
        style.WindowPadding = ImVec2(16, 16);
        style.FramePadding = ImVec2(10, 6);
        style.ItemSpacing = ImVec2(10, 8);
        style.ItemInnerSpacing = ImVec2(8, 6);
        style.IndentSpacing = 22.0f;

        style.WindowRounding = 12.0f;
        style.ChildRounding = 12.0f;
        style.FrameRounding = 6.0f;
        style.PopupRounding = 12.0f;
        style.ScrollbarRounding = 6.0f;
        style.ScrollbarSize = 8.0f;
        style.GrabRounding = 4.0f;
        style.TabRounding = 6.0f;

        style.WindowBorderSize = 0.0f;
        style.ChildBorderSize = 0.0f;
        style.FrameBorderSize = 0.0f;
        style.PopupBorderSize = 1.0f;
    }

    void ResetToDefault()
    {
        WindowBg = Defaults::WindowBg;
        PopupBg = Defaults::PopupBg;
        Border = Defaults::Border;
        SidebarBg = Defaults::SidebarBg;
        MainContentBg = Defaults::MainContentBg;
        CardBg = Defaults::CardBg;
        FrameBg = Defaults::FrameBg;
        Header = Defaults::Header;
        Button = Defaults::Button;
        ButtonHovered = Defaults::ButtonHovered;
        ButtonActive = Defaults::ButtonActive;
        Text = Defaults::Text;
        Accent = Defaults::Accent;
        DarkButton = Defaults::DarkButton;
        Placeholder = Defaults::Placeholder;
        ResetExtrasToDefault();
    }

    void SaveLastUsedTheme(int themeIndex)
    {
        FILE* f = nullptr;
        if (fopen_s(&f, GetLastThemePath(), "wb") == 0 && f) {
            fwrite(&themeIndex, sizeof(int), 1, f);
            fclose(f);
        }
    }

    int LoadLastUsedTheme()
    {
        int themeIndex = 0;
        FILE* f = nullptr;
        if (fopen_s(&f, GetLastThemePath(), "rb") == 0 && f) {
            fread(&themeIndex, sizeof(int), 1, f);
            fclose(f);
        }
        if (themeIndex < 0 || themeIndex >= 10)
            return 0;
        return themeIndex;
    }

    template<typename T>
    void ApplyExtrasPreset()
    {
        ShellTop = T::ShellTop;
        ShellBottom = T::ShellBottom;
        Background = T::Background;
        TabInactive = T::TabInactive;
        TabHovered = T::TabHovered;
        TabActive = T::TabActive;
        FrameBackground = T::FrameBackground;
        FrameHover = T::FrameHover;
        CheckboxActive = T::CheckboxActive;
        AccentBlue = T::AccentBlue;
        AccentCyan = T::AccentCyan;
        AccentPurple = T::AccentPurple;
        AccentSecondary = T::AccentSecondary;
        WatermarkText = T::WatermarkText;
        WatermarkBackground = T::WatermarkBackground;
    }

    void LoadLastThemeOrDefault()
    {
        ThemePreset presets[10];
        int count = 0;
        LoadPresets(presets, count);

        int lastTheme = LoadLastUsedTheme();

        if (lastTheme == 0) {
            // Deep Blue: shared colors
            WindowBg = DeepBlue::WindowBg; PopupBg = DeepBlue::PopupBg;
            Border = DeepBlue::Border; SidebarBg = DeepBlue::SidebarBg;
            MainContentBg = DeepBlue::MainContentBg; CardBg = DeepBlue::CardBg;
            FrameBg = DeepBlue::FrameBg; Header = DeepBlue::Header;
            Button = DeepBlue::Button; ButtonHovered = DeepBlue::ButtonHovered;
            ButtonActive = DeepBlue::ButtonActive; Text = DeepBlue::Text;
            Accent = DeepBlue::Accent; DarkButton = DeepBlue::DarkButton;
            Placeholder = DeepBlue::Placeholder;
            // Deep Blue: CS2-exclusive extras
            ApplyExtrasPreset<DeepBlueExtras>();
        }
        else if (lastTheme == 1) {
            // Dark Purple: shared colors
            WindowBg = DarkPurple::WindowBg; PopupBg = DarkPurple::PopupBg;
            Border = DarkPurple::Border; SidebarBg = DarkPurple::SidebarBg;
            MainContentBg = DarkPurple::MainContentBg; CardBg = DarkPurple::CardBg;
            FrameBg = DarkPurple::FrameBg; Header = DarkPurple::Header;
            Button = DarkPurple::Button; ButtonHovered = DarkPurple::ButtonHovered;
            ButtonActive = DarkPurple::ButtonActive; Text = DarkPurple::Text;
            Accent = DarkPurple::Accent; DarkButton = DarkPurple::DarkButton;
            Placeholder = DarkPurple::Placeholder;
            // Dark Purple: CS2-exclusive extras
            ApplyExtrasPreset<DarkPurpleExtras>();
        }
        else if (lastTheme >= 2 && lastTheme < 10 && presets[lastTheme].Valid) {
            ApplyPreset(lastTheme, presets[lastTheme]);
        }
        else {
            ResetToDefault();
            ApplyTheme();
            ApplyExtras();
            return;
        }

        ApplyTheme();
        ApplyExtras();
    }

    bool LoadPresets(ThemePreset presets[10], int& outCount)
    {
        for (int i = 0; i < 10; i++) {
            presets[i].Valid = false;
            presets[i].Name[0] = '\0';
        }

        // Built-in themes (always hardcoded, never overwritten by file)
        presets[0].Valid = true;
        strncpy_s(presets[0].Name, "SunSet", 63);
        presets[0].Colors[0] = DeepBlue::WindowBg;
        presets[0].Colors[1] = DeepBlue::PopupBg;
        presets[0].Colors[2] = DeepBlue::Border;
        presets[0].Colors[3] = DeepBlue::SidebarBg;
        presets[0].Colors[4] = DeepBlue::MainContentBg;
        presets[0].Colors[5] = DeepBlue::CardBg;
        presets[0].Colors[6] = DeepBlue::FrameBg;
        presets[0].Colors[7] = DeepBlue::Header;
        presets[0].Colors[8] = DeepBlue::Button;
        presets[0].Colors[9] = DeepBlue::ButtonHovered;
        presets[0].Colors[10] = DeepBlue::ButtonActive;
        presets[0].Colors[11] = DeepBlue::Text;
        presets[0].Colors[12] = DeepBlue::Accent;
        presets[0].Colors[13] = DeepBlue::DarkButton;
        presets[0].Colors[14] = DeepBlue::Placeholder;

        presets[1].Valid = true;
        strncpy_s(presets[1].Name, "Dusk", 63);
        presets[1].Colors[0] = DarkPurple::WindowBg;
        presets[1].Colors[1] = DarkPurple::PopupBg;
        presets[1].Colors[2] = DarkPurple::Border;
        presets[1].Colors[3] = DarkPurple::SidebarBg;
        presets[1].Colors[4] = DarkPurple::MainContentBg;
        presets[1].Colors[5] = DarkPurple::CardBg;
        presets[1].Colors[6] = DarkPurple::FrameBg;
        presets[1].Colors[7] = DarkPurple::Header;
        presets[1].Colors[8] = DarkPurple::Button;
        presets[1].Colors[9] = DarkPurple::ButtonHovered;
        presets[1].Colors[10] = DarkPurple::ButtonActive;
        presets[1].Colors[11] = DarkPurple::Text;
        presets[1].Colors[12] = DarkPurple::Accent;
        presets[1].Colors[13] = DarkPurple::DarkButton;
        presets[1].Colors[14] = DarkPurple::Placeholder;

        // Load user slots (2-9) from file, preserving built-in themes
        FILE* f = nullptr;
        if (fopen_s(&f, GetThemesPath(), "rb") == 0 && f) {
            ThemePreset filePresets[10];
            size_t read = fread(filePresets, sizeof(ThemePreset), 10, f);
            fclose(f);

            // Only copy user slots (2-9) from file, keep built-in themes intact
            for (int i = 2; i < 10 && (int)read > i; i++) {
                presets[i] = filePresets[i];
            }
        }

        outCount = 10;
        return true;
    }

    bool SavePreset(int slot, const char* name, const ImVec4 colors[15])
    {
        if (slot < 0 || slot >= 10) return false;

        ThemePreset presets[10];
        int count = 0;
        LoadPresets(presets, count);

        presets[slot].Valid = true;
        strncpy_s(presets[slot].Name, name, 63);
        for (int i = 0; i < 15; i++)
            presets[slot].Colors[i] = colors[i];

        FILE* f = nullptr;
        if (fopen_s(&f, GetThemesPath(), "wb") == 0 && f) {
            fwrite(presets, sizeof(ThemePreset), 10, f);
            fclose(f);

            // Also save CS2-extras for this slot
            SaveExtras(slot);
            return true;
        }
        return false;
    }

    bool DeletePreset(int slot)
    {
        if (slot < 2 || slot >= 10) return false;

        ThemePreset presets[10];
        int count = 0;
        LoadPresets(presets, count);
        presets[slot].Valid = false;
        presets[slot].Name[0] = '\0';

        // Write all presets to file (built-in themes will be preserved by LoadPresets)
        FILE* f = nullptr;
        if (fopen_s(&f, GetThemesPath(), "wb") == 0 && f) {
            // Restore built-in themes before writing
            presets[0].Valid = true;
            strncpy_s(presets[0].Name, "SunSet", 63);
            presets[0].Colors[0] = DeepBlue::WindowBg;
            presets[0].Colors[1] = DeepBlue::PopupBg;
            presets[0].Colors[2] = DeepBlue::Border;
            presets[0].Colors[3] = DeepBlue::SidebarBg;
            presets[0].Colors[4] = DeepBlue::MainContentBg;
            presets[0].Colors[5] = DeepBlue::CardBg;
            presets[0].Colors[6] = DeepBlue::FrameBg;
            presets[0].Colors[7] = DeepBlue::Header;
            presets[0].Colors[8] = DeepBlue::Button;
            presets[0].Colors[9] = DeepBlue::ButtonHovered;
            presets[0].Colors[10] = DeepBlue::ButtonActive;
            presets[0].Colors[11] = DeepBlue::Text;
            presets[0].Colors[12] = DeepBlue::Accent;
            presets[0].Colors[13] = DeepBlue::DarkButton;
            presets[0].Colors[14] = DeepBlue::Placeholder;

            presets[1].Valid = true;
            strncpy_s(presets[1].Name, "Dusk", 63);
            presets[1].Colors[0] = DarkPurple::WindowBg;
            presets[1].Colors[1] = DarkPurple::PopupBg;
            presets[1].Colors[2] = DarkPurple::Border;
            presets[1].Colors[3] = DarkPurple::SidebarBg;
            presets[1].Colors[4] = DarkPurple::MainContentBg;
            presets[1].Colors[5] = DarkPurple::CardBg;
            presets[1].Colors[6] = DarkPurple::FrameBg;
            presets[1].Colors[7] = DarkPurple::Header;
            presets[1].Colors[8] = DarkPurple::Button;
            presets[1].Colors[9] = DarkPurple::ButtonHovered;
            presets[1].Colors[10] = DarkPurple::ButtonActive;
            presets[1].Colors[11] = DarkPurple::Text;
            presets[1].Colors[12] = DarkPurple::Accent;
            presets[1].Colors[13] = DarkPurple::DarkButton;
            presets[1].Colors[14] = DarkPurple::Placeholder;

            fwrite(presets, sizeof(ThemePreset), 10, f);
            fclose(f);

            // Also clean up extras JSON for this slot
            nlohmann::json j;
            std::ifstream inFile(GetExtrasPath());
            if (inFile.is_open()) {
                try { inFile >> j; } catch (...) { j = nlohmann::json(); }
                inFile.close();
            }
            if (j.contains("slots") && j["slots"].is_array() && j["slots"].size() > (size_t)slot) {
                j["slots"][slot]["valid"] = false;
                std::ofstream outFile(GetExtrasPath());
                if (outFile.is_open()) {
                    outFile << j.dump(2);
                    outFile.close();
                }
            }

            return true;
        }
        return false;
    }

    void ApplyPreset(int slot, const ThemePreset& preset)
    {
        if (!preset.Valid) return;

        const ImVec4* src = preset.Colors;
        WindowBg = src[0]; FixZero(WindowBg);
        PopupBg = src[1]; FixZero(PopupBg);
        Border = src[2]; FixZero(Border);
        SidebarBg = src[3]; FixZero(SidebarBg);
        MainContentBg = src[4]; FixZero(MainContentBg);
        CardBg = src[5]; FixZero(CardBg);
        FrameBg = src[6]; FixZero(FrameBg);
        Header = src[7]; FixZero(Header);
        Button = src[8]; FixZero(Button);
        ButtonHovered = src[9]; FixZero(ButtonHovered);
        ButtonActive = src[10]; FixZero(ButtonActive);
        Text = src[11]; FixZero(Text);
        Accent = src[12]; FixZero(Accent);
        DarkButton = src[13]; FixZero(DarkButton);
        Placeholder = src[14]; FixZero(Placeholder);

        ApplyTheme();

        // Apply CS2-extras based on slot (built-in themes have their own extras)
        if (slot == 0) {
            ApplyExtrasPreset<DeepBlueExtras>();
        }
        else if (slot == 1) {
            ApplyExtrasPreset<DarkPurpleExtras>();
        }
        else {
            // For user themes (2-9), try to load saved extras or reset to defaults
            if (!LoadExtras(slot))
                ResetExtrasToDefault();
        }
        ApplyExtras();
    }

    void GetCurrentColors(ImVec4 colors[15])
    {
        colors[0] = WindowBg; colors[1] = PopupBg; colors[2] = Border;
        colors[3] = SidebarBg; colors[4] = MainContentBg; colors[5] = CardBg;
        colors[6] = FrameBg; colors[7] = Header; colors[8] = Button;
        colors[9] = ButtonHovered; colors[10] = ButtonActive; colors[11] = Text;
        colors[12] = Accent; colors[13] = DarkButton; colors[14] = Placeholder;
    }

    // ====================== CS2-EXCLUSIVE EXTRAS (JSON) ======================

    void ResetExtrasToDefault()
    {
        ShellTop = ImVec4(8 / 255.0f, 5 / 255.0f, 10 / 255.0f, 1.0f);
        ShellBottom = ImVec4(20 / 255.0f, 9 / 255.0f, 15 / 255.0f, 1.0f);
        Background = ImVec4(13 / 255.0f, 8 / 255.0f, 11 / 255.0f, 236 / 255.0f);
        TabInactive = ImVec4(0.20f, 0.08f, 0.06f, 0.35f);
        TabHovered = ImVec4(0.30f, 0.12f, 0.07f, 0.55f);
        TabActive = ImVec4(0.38f, 0.16f, 0.08f, 0.75f);
        FrameBackground = ImVec4(0.12f, 0.05f, 0.03f, 0.42f);
        FrameHover = ImVec4(0.28f, 0.12f, 0.05f, 0.55f);
        CheckboxActive = ImVec4(255 / 255.0f, 140 / 255.0f, 40 / 255.0f, 255 / 255.0f);
        AccentBlue = ImVec4(255 / 255.0f, 120 / 255.0f, 30 / 255.0f, 1.0f);
        AccentCyan = ImVec4(255 / 255.0f, 170 / 255.0f, 60 / 255.0f, 1.0f);
        AccentPurple = ImVec4(210 / 255.0f, 60 / 255.0f, 110 / 255.0f, 1.0f);
        AccentSecondary = ImVec4(200 / 255.0f, 170 / 255.0f, 150 / 255.0f, 1.0f);
        WatermarkText = ImVec4(255 / 255.0f, 140 / 255.0f, 40 / 255.0f, 1.0f);
        WatermarkBackground = ImVec4(10 / 255.0f, 6 / 255.0f, 9 / 255.0f, 0.90f);
    }

    void GetCurrentExtras(ImVec4 colors[19])
    {
        colors[0] = ShellTop; colors[1] = ShellBottom; colors[2] = Background;
        colors[3] = TabInactive; colors[4] = TabHovered; colors[5] = TabActive;
        colors[6] = FrameBackground; colors[7] = FrameHover; colors[8] = CheckboxActive;
        colors[9] = AccentBlue; colors[10] = AccentCyan; colors[11] = AccentPurple;
        colors[12] = AccentSecondary; colors[13] = WatermarkText; colors[14] = WatermarkBackground;
        // Also include shared colors for completeness
        colors[15] = WindowBg; colors[16] = Text; colors[17] = Accent; colors[18] = Border;
    }

    bool SaveExtras(int themeSlot)
    {
        if (themeSlot < 0 || themeSlot >= 10) return false;

        // Load existing extras file
        nlohmann::json j;
        std::ifstream inFile(GetExtrasPath());
        if (inFile.is_open()) {
            try { inFile >> j; } catch (...) { j = nlohmann::json(); }
            inFile.close();
        }

        // Ensure slots array exists
        if (!j.contains("slots") || !j["slots"].is_array())
            j["slots"] = nlohmann::json::array();

        // Ensure we have 10 slots
        while (j["slots"].size() < 10)
            j["slots"].push_back(nlohmann::json::object());

        // Save current extras to the slot
        auto& slot = j["slots"][themeSlot];
        slot["valid"] = true;

        auto saveColor = [](nlohmann::json& j, const char* key, const ImVec4& c) {
            j[key] = nlohmann::json::array({c.x, c.y, c.z, c.w});
        };

        saveColor(slot, "shellTop", ShellTop);
        saveColor(slot, "shellBottom", ShellBottom);
        saveColor(slot, "background", Background);
        saveColor(slot, "tabInactive", TabInactive);
        saveColor(slot, "tabHovered", TabHovered);
        saveColor(slot, "tabActive", TabActive);
        saveColor(slot, "frameBackground", FrameBackground);
        saveColor(slot, "frameHover", FrameHover);
        saveColor(slot, "checkboxActive", CheckboxActive);
        saveColor(slot, "accentBlue", AccentBlue);
        saveColor(slot, "accentCyan", AccentCyan);
        saveColor(slot, "accentPurple", AccentPurple);
        saveColor(slot, "accentSecondary", AccentSecondary);
        saveColor(slot, "watermarkText", WatermarkText);
        saveColor(slot, "watermarkBackground", WatermarkBackground);

        // Also save shared colors for reference
        saveColor(slot, "windowBg", WindowBg);
        saveColor(slot, "text", Text);
        saveColor(slot, "accent", Accent);
        saveColor(slot, "border", Border);

        std::ofstream outFile(GetExtrasPath());
        if (outFile.is_open()) {
            outFile << j.dump(2);
            outFile.close();
            return true;
        }
        return false;
    }

    bool LoadExtras(int themeSlot)
    {
        if (themeSlot < 0 || themeSlot >= 10) return false;

        std::ifstream inFile(GetExtrasPath());
        if (!inFile.is_open()) return false;

        nlohmann::json j;
        try { inFile >> j; } catch (...) { inFile.close(); return false; }
        inFile.close();

        if (!j.contains("slots") || !j["slots"].is_array()) return false;
        if (j["slots"].size() <= (size_t)themeSlot) return false;

        auto& slot = j["slots"][themeSlot];
        if (!slot.contains("valid") || !slot["valid"].get<bool>()) return false;

        auto loadColor = [](const nlohmann::json& j, const char* key, ImVec4& out) -> bool {
            if (!j.contains(key) || !j[key].is_array() || j[key].size() < 4) return false;
            out.x = j[key][0].get<float>();
            out.y = j[key][1].get<float>();
            out.z = j[key][2].get<float>();
            out.w = j[key][3].get<float>();
            return true;
        };

        loadColor(slot, "shellTop", ShellTop);
        loadColor(slot, "shellBottom", ShellBottom);
        loadColor(slot, "background", Background);
        loadColor(slot, "tabInactive", TabInactive);
        loadColor(slot, "tabHovered", TabHovered);
        loadColor(slot, "tabActive", TabActive);
        loadColor(slot, "frameBackground", FrameBackground);
        loadColor(slot, "frameHover", FrameHover);
        loadColor(slot, "checkboxActive", CheckboxActive);
        loadColor(slot, "accentBlue", AccentBlue);
        loadColor(slot, "accentCyan", AccentCyan);
        loadColor(slot, "accentPurple", AccentPurple);
        loadColor(slot, "accentSecondary", AccentSecondary);
        loadColor(slot, "watermarkText", WatermarkText);
        loadColor(slot, "watermarkBackground", WatermarkBackground);

        return true;
    }

    void ApplyExtras()
    {
        // Sync CS2 External color struct
        AppSettings::Get().colors.SyncFromTheme();
    }
}
