#pragma once

#include <string>
#include "../ImGui/imgui.h"

// ============================================================================
// CONFIG / ANIMATION HELPERS
// ============================================================================

namespace ConfigHelpers {
    float Lerp(float a, float b, float t);
    ImVec4 LerpColor(const ImVec4& a, const ImVec4& b, float t);
}

// ============================================================================
// FONT AWESOME GLYPH HELPERS
// ============================================================================

namespace FontAwesome {
    // Glyph constants (initialized once, used by config buttons)
    extern const char* kFaRefresh;
    extern const char* kFaCopy;
    extern const char* kFaTrash;
    extern const char* kFaDownload;
    extern const char* kFaEdit;
    extern const char* kFaCheck;
    extern const char* kFaCrosshairs;
    extern const char* kFaEye;
    extern const char* kFaCogs;
    extern const char* kFaFolder;
    extern const char* kFaPalette;

    /// Loads the FontAwesome font into ImGui if not already loaded.
    void EnsureLoaded();

    /// Returns the FontAwesome font, or nullptr when it could not be loaded.
    /// Never returns the weapon icon font: its glyphs are weapon silhouettes.
    ImFont* GetIconFont();

    // Convenience accessors for glyphs (with ASCII fallback)
    const char* RefreshGlyph();
    const char* CopyGlyph();
    const char* TrashGlyph();
    const char* DownloadGlyph();
    const char* EditGlyph();
    const char* CheckGlyph();
    const char* CrosshairsGlyph();
    const char* EyeGlyph();
    const char* CogsGlyph();
    const char* FolderGlyph();
    const char* PaletteGlyph();
}

// ============================================================================
// STRING UTILITIES
// ============================================================================

namespace StringUtil {
    /// Trims leading and trailing whitespace.
    std::string Trim(std::string value);

    /// Removes invalid filesystem characters from a config name.
    std::string SanitizeConfigName(std::string value);

    /// Formats a file's last-write time as "Updated DD/MM/YYYY".
    std::string FormatFileTimestamp(const std::string& filePath);
}
