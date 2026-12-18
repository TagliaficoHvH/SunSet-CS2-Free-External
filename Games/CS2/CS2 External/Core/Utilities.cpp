#include "Utilities.h"

#include <Windows.h>
#include <algorithm>
#include <cctype>

#include "../ImGui/imgui.h"
#include "../FA_Solid_Embedded.h"
#include "../cs/render/render.h"

// ============================================================================
// CONFIG / ANIMATION HELPERS
// ============================================================================

namespace ConfigHelpers {
    float Lerp(float a, float b, float t) {
        return a + (b - a) * t;
    }

    ImVec4 LerpColor(const ImVec4& a, const ImVec4& b, float t) {
        return ImVec4(
            Lerp(a.x, b.x, t),
            Lerp(a.y, b.y, t),
            Lerp(a.z, b.z, t),
            Lerp(a.w, b.w, t)
        );
    }
}

// ============================================================================
// FONT AWESOME GLYPH HELPERS
// ============================================================================

namespace FontAwesome {
    const char* kFaRefresh  = "\xEF\x8B\xB1";
    const char* kFaCopy     = "\xEF\x83\x85";
    const char* kFaTrash    = "\xEF\x87\xB8";
    const char* kFaDownload = "\xEF\x80\x99";
    const char* kFaEdit     = "\xEF\x81\x84";
    const char* kFaCheck    = "\xEF\x80\x8C";
    const char* kFaCrosshairs = "\xEF\x81\x9B";
    const char* kFaEye        = "\xEF\x81\xAE";
    const char* kFaCogs       = "\xEF\x82\x85";
    const char* kFaFolder     = "\xEF\x81\xBB";
    const char* kFaPalette    = "\xEF\x94\xBF";

    static ImFont* g_font = nullptr;
    static bool g_loadAttempted = false;
    // AddFontFromMemoryTTF() only stores the pointer, so the ranges must outlive the atlas.
    static ImVector<ImWchar> g_ranges;

    void EnsureLoaded() {
        if (g_font || g_loadAttempted) return;
        if (ImGui::GetCurrentContext() == nullptr) return;

        g_loadAttempted = true;

        ImGuiIO& io = ImGui::GetIO();
        ImFontGlyphRangesBuilder builder;
        builder.AddText(kFaRefresh);
        builder.AddText(kFaCopy);
        builder.AddText(kFaTrash);
        builder.AddText(kFaDownload);
        builder.AddText(kFaEdit);
        builder.AddText(kFaCheck);
        builder.AddText(kFaCrosshairs);
        builder.AddText(kFaEye);
        builder.AddText(kFaCogs);
        builder.AddText(kFaFolder);
        builder.AddText(kFaPalette);

        g_ranges.clear();
        builder.BuildRanges(&g_ranges);

        ImFontConfig cfg;
        cfg.FontDataOwnedByAtlas = false;
        cfg.PixelSnapH = true;
        cfg.OversampleH = 2;
        cfg.OversampleV = 2;
        g_font = io.Fonts->AddFontFromMemoryTTF(
            (void*)kFASolidData, (int)kFASolidSize, 18.0f, &cfg, g_ranges.Data);
    }

    ImFont* GetIconFont() {
        EnsureLoaded();
        return g_font;
    }

    const char* RefreshGlyph()  { return g_font ? kFaRefresh  : "R"; }
    const char* CopyGlyph()     { return g_font ? kFaCopy     : "C"; }
    const char* TrashGlyph()    { return g_font ? kFaTrash    : "X"; }
    const char* DownloadGlyph() { return g_font ? kFaDownload : "L"; }
    const char* EditGlyph()     { return g_font ? kFaEdit     : "E"; }
    const char* CheckGlyph()    { return g_font ? kFaCheck    : "V"; }
    const char* CrosshairsGlyph() { return g_font ? kFaCrosshairs : "A"; }
    const char* EyeGlyph()        { return g_font ? kFaEye        : "V"; }
    const char* CogsGlyph()       { return g_font ? kFaCogs       : "M"; }
    const char* FolderGlyph()     { return g_font ? kFaFolder     : "C"; }
    const char* PaletteGlyph()    { return g_font ? kFaPalette    : "S"; }
}

// ============================================================================
// STRING UTILITIES
// ============================================================================

namespace StringUtil {
    std::string Trim(std::string value) {
        auto isSpace = [](unsigned char ch) { return std::isspace(ch) != 0; };
        value.erase(value.begin(), std::find_if_not(value.begin(), value.end(), isSpace));
        value.erase(std::find_if_not(value.rbegin(), value.rend(), isSpace).base(), value.end());
        return value;
    }

    std::string SanitizeConfigName(std::string value) {
        value = Trim(std::move(value));
        for (char& c : value) {
            if (c == '/' || c == '\\' || c == ':' || c == '*' ||
                c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
                c = '_';
        }
        while (!value.empty() && (value.back() == ' ' || value.back() == '.'))
            value.pop_back();
        return value;
    }

    std::string FormatFileTimestamp(const std::string& filePath) {
        WIN32_FILE_ATTRIBUTE_DATA attr = {};
        if (!GetFileAttributesExA(filePath.c_str(), GetFileExInfoStandard, &attr))
            return "Stored locally";

        FILETIME localTime = {};
        SYSTEMTIME time = {};
        if (!FileTimeToLocalFileTime(&attr.ftLastWriteTime, &localTime) ||
            !FileTimeToSystemTime(&localTime, &time))
            return "Stored locally";

        char buffer[64] = {};
        sprintf_s(buffer, "Updated %02u/%02u/%04u", time.wDay, time.wMonth, time.wYear);
        return buffer;
    }
}
