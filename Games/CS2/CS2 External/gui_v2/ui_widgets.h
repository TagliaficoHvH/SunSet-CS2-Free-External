#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "../ImGui/imgui.h"
#include "../cs/settings/Settings.h"
#include <cstddef>

namespace ui
{
enum class CheckboxIcon
{
    None,
    Info,
    Warning,
    Danger,
};

enum class ButtonStyle
{
    Default,
    Primary,
    Danger,
};

void SetAnimationsEnabled(bool enabled);
void SetMuted(bool muted);
bool Button(const char* label, const ImVec2& size, const ImVec4& accent,
    ButtonStyle style = ButtonStyle::Default);
bool InputText(const char* label, char* buffer, std::size_t buffer_size,
    const ImVec4& accent, float width = 214.0f,
    ImGuiInputTextFlags flags = ImGuiInputTextFlags_None);
bool Checkbox(const char* label, bool* value, const ImVec4& accent,
    CheckboxIcon icon = CheckboxIcon::None, const char* description = nullptr,
    int* key = nullptr, int* mode = nullptr,
    const char* featureName = nullptr);
bool ColorPicker(const char* label, ImVec4* color, const ImVec4& accent);
bool SliderFloat(const char* label, float* value, float minimum, float maximum,
    const ImVec4& accent, const char* format = "%.2f");
bool SliderInt(const char* label, int* value, int minimum, int maximum,
    const ImVec4& accent, const char* format = "%d");
bool Combo(const char* label, int* value, const char* const items[], int count,
    const ImVec4& accent);
bool MultiCombo(const char* label, bool values[], const char* const items[], int count,
    const ImVec4& accent);
bool SubTabs(const char* id, int* selected, const char* const items[], int count,
    const ImVec4& accent);
bool Keybind(const char* label, int* key, int* mode, const ImVec4& accent);
bool JumpKeySelector(const char* label, JumpKey* key, const ImVec4& accent);
} // namespace ui
