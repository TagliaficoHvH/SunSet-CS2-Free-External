# Changelog - Infernium CS2

## Session 2026-06-01

### ESP
- **esp.cpp**: Reduced Chinese hat ESP outline thickness from `thickness + 1.0f` to `thickness + 0.5f`, brim lines from `1.4f` to `1.0f`, and spoke lines from `1.2f` to `0.8f`.

### Aimbot
- **UiAimbot.cpp**: Changed global FOV slider minimum from `1.0f` to `0.0f`.
- **UiAimbot.cpp**: Changed per-weapon FOV slider minimum from `1.0f` to `0.0f`.
- **Settings.h**: Added `bool visibilityCheck` to `WeaponAimConfig` struct.
- **Settings.h**: Added `GetEffectiveVisCheck(uint16_t weaponId)` to `Aimbot` struct.
- **aimbot.cpp**: Entity scan now uses `ab.GetEffectiveVisCheck(currentWeaponId)` instead of the global `ab.visibilityCheck`.
- **UiAimbot.cpp**: Added "Visibility Check" checkbox inside the per-weapon **Weapon Settings** panel.
- **UiAimbot.cpp**: Fixed ImGui ID collision by appending `##Weapon` to the per-weapon Visibility Check label.
- **ConfigManager.cpp**: Save/load `visibilityCheck` for each weapon config entry under `aimbotWeaponCfgs`.

### Crosshair
- **Settings.h**: Added `bool forceSniperCrosshair = false` to `Crosshair` struct.
- **ConfigManager.cpp**: Save/load `forceSniperCrosshair` in crosshair settings.
- **UiMisc.cpp**: Added "Force Sniper Crosshair" checkbox under GUI Elements.
- **main.cpp**: `DrawCrosshair()` now forces the custom crosshair to display while holding a sniper rifle (AWP, Scout/SSG 08, SCAR-20, G3SG1) and **not scoped**, when the feature is enabled.
- **main.cpp**: Fixed crosshair asymmetry by snapping `center`, `size`, and `thickness` to exact integer pixels using `roundf()` before drawing lines. This prevents half-pixel anti-aliasing from making one side shorter.
