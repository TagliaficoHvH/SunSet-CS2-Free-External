#include "Settings.h"
#include "Theme.h"

void AppSettings::ResetToDefault() {
    *this = AppSettings();
}

void AppSettings::Colors::SyncFromTheme() {
    // Map from Theme active colors to legacy Colors struct
    shellTop = Theme::ShellTop;
    shellBottom = Theme::ShellBottom;
    accentBlue = Theme::AccentBlue;
    accentCyan = Theme::AccentCyan;
    accentPurple = Theme::AccentPurple;
    accentSecondary = Theme::AccentSecondary;

    // Tab colors
    tabInactive = Theme::TabInactive;
    tabHovered = Theme::TabHovered;
    tabActive = Theme::TabActive;

    // Frame colors
    frameBackground = Theme::FrameBackground;
    frameHover = Theme::FrameHover;

    // Button
    button = Theme::Button;

    // Checkbox accent
    checkboxActive = Theme::CheckboxActive;

    // Watermark
    watermarkText = Theme::WatermarkText;
    watermarkBackground = Theme::WatermarkBackground;
}
