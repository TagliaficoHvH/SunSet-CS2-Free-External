#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "ui_widgets.h"
#include "NewGuiToggleSound.hpp"
#include "app_context.h"
#include "../cs/settings/CheckboxKeybinds.h"

#include <Windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
enum class MenuSound { ToggleOn, ToggleOff, Slider, ComboOpen, Select, Count };

struct Particle
{
    ImVec2 position{};
    ImVec2 velocity{};
    float life = 0.0f;
    float size = 0.0f;
    ImU32 color = 0;
};

struct ToggleAnimation
{
    float value = 0.0f;
    std::vector<Particle> particles;
};

struct SliderAnimation
{
    float value = -1.0f;
    int direction = 1;
    std::vector<Particle> particles;
};

struct SubTabAnimation
{
    float position = -1.0f;
};

enum class KeybindMode { Hold, Toggle, Always };

struct KeybindState
{
    int key = 0;
    KeybindMode mode = KeybindMode::Toggle;
    bool listening = false;
    bool waiting_for_release = false;
    bool previous_down = false;
};

bool g_animations_enabled = true;
bool g_muted = false;
std::unordered_map<ImGuiID, ToggleAnimation> g_toggle_animations;
std::unordered_map<ImGuiID, SliderAnimation> g_slider_animations;
std::unordered_map<ImGuiID, SubTabAnimation> g_subtab_animations;
std::unordered_map<ImGuiID, KeybindState> g_keybind_states;

struct JumpKeySelectorState
{
    JumpKey key;
    bool listening = false;
    bool waiting_for_release = false;
};
std::unordered_map<ImGuiID, JumpKeySelectorState> g_jumpkey_states;

ImVec4 Lerp(const ImVec4& from, const ImVec4& to, float amount)
{
    return ImVec4(from.x + (to.x - from.x) * amount, from.y + (to.y - from.y) * amount,
        from.z + (to.z - from.z) * amount, from.w + (to.w - from.w) * amount);
}

void AppendU16(std::vector<std::uint8_t>& output, std::uint16_t value)
{
    output.push_back(static_cast<std::uint8_t>(value));
    output.push_back(static_cast<std::uint8_t>(value >> 8U));
}

void AppendU32(std::vector<std::uint8_t>& output, std::uint32_t value)
{
    output.push_back(static_cast<std::uint8_t>(value));
    output.push_back(static_cast<std::uint8_t>(value >> 8U));
    output.push_back(static_cast<std::uint8_t>(value >> 16U));
    output.push_back(static_cast<std::uint8_t>(value >> 24U));
}

std::vector<std::uint8_t> BuildSound(MenuSound sound)
{
    constexpr int sample_rate = 44100;
    constexpr float pi = 3.14159265358979323846f;
    const float duration = sound == MenuSound::Slider ? 0.050f :
        sound == MenuSound::Select ? 0.070f : 0.105f;
    std::vector<std::int16_t> samples(static_cast<std::size_t>(sample_rate * duration));
    std::uint32_t noise_state = 0xA341316CU;
    float filtered_noise = 0.0f;

    for (int index = 0; index < static_cast<int>(samples.size()); ++index)
    {
        const float time = static_cast<float>(index) / sample_rate;
        const float progress = time / duration;
        noise_state = noise_state * 1664525U + 1013904223U;
        const float noise = static_cast<float>((noise_state >> 8U) & 0xFFFFU) / 32767.5f - 1.0f;
        filtered_noise += (noise - filtered_noise) * 0.16f;
        float sample = 0.0f;

        if (sound == MenuSound::ToggleOn)
        {
            const float rise = std::sin(pi * progress);
            const float pop_time = time - 0.070f;
            const float pop = pop_time > 0.0f ? std::exp(-95.0f * pop_time) : 0.0f;
            const float frequency = 420.0f + 1160.0f * progress * progress;
            sample = filtered_noise * rise * 0.13f
                + std::sin(2.0f * pi * frequency * time) * rise * 0.075f
                + std::sin(2.0f * pi * 860.0f * pop_time) * pop * 0.22f
                + filtered_noise * pop * 0.15f;
        }
        else if (sound == MenuSound::ToggleOff)
        {
            const float fall = std::sin(pi * progress);
            const float pop_time = time - 0.018f;
            const float pop = pop_time > 0.0f ? std::exp(-105.0f * pop_time) : 0.0f;
            sample = filtered_noise * fall * 0.11f
                + std::sin(2.0f * pi * (1420.0f - 1040.0f * progress) * time) * fall * 0.065f
                + std::sin(2.0f * pi * 520.0f * pop_time) * pop * 0.20f
                + filtered_noise * pop * 0.14f;
        }
        else if (sound == MenuSound::Slider)
        {
            const float sweep = std::sin(pi * progress);
            const float tick = std::exp(-125.0f * time);
            sample = filtered_noise * sweep * 0.075f
                + std::sin(2.0f * pi * (760.0f + 480.0f * progress) * time) * sweep * 0.055f
                + std::sin(2.0f * pi * 1320.0f * time) * tick * 0.075f;
        }
        else if (sound == MenuSound::ComboOpen)
        {
            const float sweep = std::sin(pi * progress);
            const float pop_time = time - 0.060f;
            const float pop = pop_time > 0.0f ? std::exp(-100.0f * pop_time) : 0.0f;
            sample = filtered_noise * sweep * 0.085f
                + std::sin(2.0f * pi * (510.0f + 680.0f * progress) * time) * sweep * 0.070f
                + std::sin(2.0f * pi * 790.0f * pop_time) * pop * 0.11f;
        }
        else
        {
            const float pop = std::exp(-78.0f * time);
            const float sparkle = std::exp(-145.0f * time);
            sample = std::sin(2.0f * pi * 720.0f * time) * pop * 0.14f
                + std::sin(2.0f * pi * 1440.0f * time) * sparkle * 0.055f
                + filtered_noise * sparkle * 0.11f;
        }
        samples[static_cast<std::size_t>(index)] = static_cast<std::int16_t>(
            std::clamp(sample, -1.0f, 1.0f) * 32767.0f);
    }

    const std::uint32_t data_size = static_cast<std::uint32_t>(samples.size() * sizeof(std::int16_t));
    std::vector<std::uint8_t> wave;
    wave.reserve(44U + data_size);
    wave.insert(wave.end(), { 'R', 'I', 'F', 'F' });
    AppendU32(wave, 36U + data_size);
    wave.insert(wave.end(), { 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ' });
    AppendU32(wave, 16U); AppendU16(wave, 1U); AppendU16(wave, 1U);
    AppendU32(wave, sample_rate); AppendU32(wave, sample_rate * sizeof(std::int16_t));
    AppendU16(wave, sizeof(std::int16_t)); AppendU16(wave, 16U);
    wave.insert(wave.end(), { 'd', 'a', 't', 'a' });
    AppendU32(wave, data_size);
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(samples.data());
    wave.insert(wave.end(), bytes, bytes + data_size);
    return wave;
}

void PlayMenuSound(MenuSound sound, DWORD cooldown = 0)
{
    if (g_muted)
        return;
    static std::vector<std::uint8_t> sounds[static_cast<int>(MenuSound::Count)];
    static ULONGLONG last_played[static_cast<int>(MenuSound::Count)]{};
    const int index = static_cast<int>(sound);
    const ULONGLONG now = GetTickCount64();
    if (cooldown != 0 && now - last_played[index] < cooldown)
        return;
    last_played[index] = now;
    if (sound == MenuSound::ToggleOn)
    {
        PlaySoundW(reinterpret_cast<LPCWSTR>(k_new_gui_toggle_sound), nullptr,
            SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
        return;
    }
    if (sounds[index].empty())
        sounds[index] = BuildSound(sound);
    PlaySoundW(reinterpret_cast<LPCWSTR>(sounds[index].data()), nullptr,
        SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

void SpawnParticles(std::vector<Particle>& particles, const ImVec2& center, ImU32 base_color, int count)
{
    if (!g_animations_enabled)
        return;
    constexpr float pi = 3.14159265358979323846f;
    for (int index = 0; index < count; ++index)
    {
        const float angle = (static_cast<float>(std::rand() % 1000) / 1000.0f) * pi * 2.0f;
        const float speed = 24.0f + static_cast<float>(std::rand() % 50);
        ImVec4 color = ImGui::ColorConvertU32ToFloat4(base_color);
        const float variation = 0.70f + static_cast<float>(std::rand() % 30) / 100.0f;
        color.x = std::min(color.x * variation, 1.0f);
        color.y = std::min(color.y * variation, 1.0f);
        color.z = std::min(color.z * variation, 1.0f);
        particles.push_back({ center, ImVec2(std::cos(angle) * speed, std::sin(angle) * speed),
            0.45f + static_cast<float>(std::rand() % 45) / 100.0f,
            2.0f + static_cast<float>(std::rand() % 3), ImGui::ColorConvertFloat4ToU32(color) });
    }
}

void UpdateParticles(std::vector<Particle>& particles, ImDrawList* draw_list)
{
    if (!g_animations_enabled)
    {
        particles.clear();
        return;
    }
    const float delta_time = ImGui::GetIO().DeltaTime;
    for (Particle& particle : particles)
    {
        particle.life -= delta_time * 2.2f;
        particle.position.x += particle.velocity.x * delta_time;
        particle.position.y += particle.velocity.y * delta_time;
        particle.velocity.y += 80.0f * delta_time;
        particle.velocity.x *= 1.0f - delta_time * 2.0f;
        if (particle.life <= 0.0f)
            continue;
        const float alpha = std::clamp(particle.life * particle.life, 0.0f, 1.0f);
        ImVec4 color = ImGui::ColorConvertU32ToFloat4(particle.color);
        color.w *= alpha;
        const float half = particle.size * 0.5f;
        draw_list->AddRectFilled(ImVec2(particle.position.x - half, particle.position.y - half),
            ImVec2(particle.position.x + half, particle.position.y + half),
            ImGui::ColorConvertFloat4ToU32(color), 1.0f);
    }
    std::erase_if(particles, [](const Particle& particle) { return particle.life <= 0.0f; });
}
} // namespace

namespace ui
{
namespace
{
constexpr float WidgetGap = 12.0f;

ImVec4 LiftColor(const ImVec4& color, float amount)
{
    return ImVec4(std::clamp(color.x + amount, 0.0f, 1.0f),
        std::clamp(color.y + amount, 0.0f, 1.0f),
        std::clamp(color.z + amount, 0.0f, 1.0f), color.w);
}

void DrawAlphaPreview(ImDrawList* draw_list, const ImVec2& minimum, const ImVec2& maximum,
    const ImVec4& color, float rounding)
{
    constexpr float tile = 5.0f;
    draw_list->AddRectFilled(minimum, maximum, IM_COL32(58, 58, 58, 255), rounding);
    const ImVec2 inner_minimum(minimum.x + 1.5f, minimum.y + 1.5f);
    const ImVec2 inner_maximum(maximum.x - 1.5f, maximum.y - 1.5f);
    draw_list->PushClipRect(inner_minimum, inner_maximum, true);
    int row = 0;
    for (float y = inner_minimum.y; y < inner_maximum.y; y += tile, ++row)
    {
        int column = 0;
        for (float x = inner_minimum.x; x < inner_maximum.x; x += tile, ++column)
        {
            if (((row + column) & 1) == 0)
            {
                draw_list->AddRectFilled(ImVec2(x, y),
                    ImVec2(std::min(x + tile, inner_maximum.x),
                        std::min(y + tile, inner_maximum.y)),
                    IM_COL32(105, 105, 105, 255));
            }
        }
    }
    draw_list->PopClipRect();
    draw_list->AddRectFilled(minimum, maximum, ImGui::ColorConvertFloat4ToU32(color), rounding);
}

void FinishWidgetRow(const ImVec2& row_position, float row_height)
{
    ImGui::SetCursorScreenPos(ImVec2(row_position.x, row_position.y + row_height));
    const float spacer_height = std::max(WidgetGap - ImGui::GetStyle().ItemSpacing.y, 0.0f);
    ImGui::Dummy(ImVec2(0.0f, spacer_height));
}

bool BeginStyledCombo(const char* id, const char* preview, const ImVec4& accent,
    ImVec2& field_min, ImVec2& field_max, float width = 214.0f)
{
    constexpr float height = 34.0f;
    width = std::min(width, ImGui::GetContentRegionAvail().x);
    field_min = ImGui::GetCursorScreenPos();
    field_max = ImVec2(field_min.x + width, field_min.y + height);

    ImGui::InvisibleButton(id, ImVec2(width, height));
    const bool hovered = ImGui::IsItemHovered();
    const bool clicked = ImGui::IsItemClicked();
    if (clicked && !ImGui::IsPopupOpen(id))
    {
        ImGui::OpenPopup(id);
        PlayMenuSound(MenuSound::ComboOpen);
    }

    const bool open = ImGui::IsPopupOpen(id);
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImU32 background = ImGui::ColorConvertFloat4ToU32(
        open ? LiftColor(g_control_background_color, 0.025f) :
        hovered ? LiftColor(g_control_background_color, 0.016f) : g_control_background_color);
    const ImU32 border = open ? ImGui::ColorConvertFloat4ToU32(accent) :
        ImGui::ColorConvertFloat4ToU32(g_line_color);
    draw_list->AddRectFilled(field_min, field_max, background, 6.0f);
    draw_list->AddRect(field_min, field_max, border, 6.0f, ImDrawFlags_None, open ? 1.5f : 1.0f);
    draw_list->AddText(
        ImVec2(field_min.x + 12.0f, field_min.y + (height - ImGui::GetFontSize()) * 0.5f),
        ImGui::ColorConvertFloat4ToU32(g_normal_color), preview);

    const float arrow_x = field_max.x - 16.0f;
    const float arrow_y = field_min.y + height * 0.5f;
    const ImU32 arrow_color = open ? ImGui::ColorConvertFloat4ToU32(accent) :
        ImGui::ColorConvertFloat4ToU32(g_icon_color);
    if (open)
    {
        draw_list->AddLine(ImVec2(arrow_x - 4.0f, arrow_y + 2.0f), ImVec2(arrow_x, arrow_y - 2.0f), arrow_color, 1.6f);
        draw_list->AddLine(ImVec2(arrow_x, arrow_y - 2.0f), ImVec2(arrow_x + 4.0f, arrow_y + 2.0f), arrow_color, 1.6f);
    }
    else
    {
        draw_list->AddLine(ImVec2(arrow_x - 4.0f, arrow_y - 2.0f), ImVec2(arrow_x, arrow_y + 2.0f), arrow_color, 1.6f);
        draw_list->AddLine(ImVec2(arrow_x, arrow_y + 2.0f), ImVec2(arrow_x + 4.0f, arrow_y - 2.0f), arrow_color, 1.6f);
    }

    if (!open)
        return false;

    ImGui::SetNextWindowPos(ImVec2(field_min.x, field_max.y + 4.0f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(width, 260.0f));
    ImVec4 selected_header = accent;
    selected_header.w = 0.18f;
    ImVec4 active_header = accent;
    active_header.w = 0.26f;
    ImGui::PushStyleColor(ImGuiCol_PopupBg, g_popup_background_color);
    ImGui::PushStyleColor(ImGuiCol_Border, g_line_color);
    ImGui::PushStyleColor(ImGuiCol_Header, selected_header);
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, LiftColor(g_control_background_color, 0.045f));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, active_header);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 6.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 6.0f);
    const bool began = ImGui::BeginPopup(id, ImGuiWindowFlags_NoMove);
    if (!began)
    {
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor(5);
    }
    return began;
}

void EndStyledCombo()
{
    ImGui::EndPopup();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(5);
}

bool ComboOption(const char* id, const char* label, bool selected, const ImVec4& accent, bool multiple)
{
    constexpr float height = 31.0f;
    const ImVec2 position = ImGui::GetCursorScreenPos();
    const ImVec2 size(ImGui::GetContentRegionAvail().x, height);
    ImGui::InvisibleButton(id, size);
    const bool hovered = ImGui::IsItemHovered();
    const bool clicked = ImGui::IsItemClicked();

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImVec2 maximum(position.x + size.x, position.y + size.y);
    if (selected)
    {
        ImVec4 selection = accent;
        selection.w = 0.10f;
        draw_list->AddRectFilled(position, maximum,
            ImGui::ColorConvertFloat4ToU32(selection), 5.0f);
        draw_list->AddRectFilled(
            ImVec2(position.x, position.y + 7.0f),
            ImVec2(position.x + 2.0f, maximum.y - 7.0f),
            ImGui::ColorConvertFloat4ToU32(accent), 1.0f);
    }
    else if (hovered)
    {
        draw_list->AddRectFilled(position, maximum,
            ImGui::ColorConvertFloat4ToU32(LiftColor(g_control_background_color, 0.03f)), 5.0f);
    }

    draw_list->AddText(
        ImVec2(position.x + 10.0f, position.y + (height - ImGui::GetFontSize()) * 0.5f),
        ImGui::ColorConvertFloat4ToU32(selected ? g_normal_color : g_inactive_color), label);

    const ImVec2 indicator(maximum.x - 12.0f, position.y + height * 0.5f);
    if (multiple)
    {
        draw_list->AddCircle(indicator, 5.0f,
            selected ? ImGui::ColorConvertFloat4ToU32(accent) :
                ImGui::ColorConvertFloat4ToU32(g_line_color), 16, 1.2f);
        if (selected)
        {
            draw_list->AddLine(ImVec2(indicator.x - 2.4f, indicator.y),
                ImVec2(indicator.x - 0.4f, indicator.y + 2.0f),
                ImGui::ColorConvertFloat4ToU32(g_normal_color), 1.3f);
            draw_list->AddLine(ImVec2(indicator.x - 0.4f, indicator.y + 2.0f),
                ImVec2(indicator.x + 3.0f, indicator.y - 2.2f),
                ImGui::ColorConvertFloat4ToU32(g_normal_color), 1.3f);
        }
    }
    else if (selected)
    {
        draw_list->AddCircleFilled(indicator, 3.0f, ImGui::ColorConvertFloat4ToU32(accent), 12);
        ImVec4 ring = accent;
        ring.w = 0.28f;
        draw_list->AddCircle(indicator, 5.5f, ImGui::ColorConvertFloat4ToU32(ring), 16, 1.0f);
    }

    return clicked;
}

std::string KeyName(int key)
{
    switch (key)
    {
    case 0: return "None";
    case VK_LBUTTON: return "Mouse 1";
    case VK_RBUTTON: return "Mouse 2";
    case VK_MBUTTON: return "Mouse 3";
    case VK_XBUTTON1: return "Mouse 4";
    case VK_XBUTTON2: return "Mouse 5";
    case VK_SHIFT: return "Shift";
    case VK_CONTROL: return "Ctrl";
    case VK_MENU: return "Alt";
    case VK_SPACE: return "Space";
    case VK_INSERT: return "Insert";
    case VK_DELETE: return "Delete";
    case VK_HOME: return "Home";
    case VK_END: return "End";
    case VK_PRIOR: return "Page Up";
    case VK_NEXT: return "Page Down";
    default: break;
    }

    UINT scan_code = MapVirtualKeyA(static_cast<UINT>(key), MAPVK_VK_TO_VSC) << 16U;
    if (key == VK_LEFT || key == VK_UP || key == VK_RIGHT || key == VK_DOWN ||
        key == VK_PRIOR || key == VK_NEXT || key == VK_END || key == VK_HOME ||
        key == VK_INSERT || key == VK_DELETE || key == VK_DIVIDE || key == VK_NUMLOCK)
    {
        scan_code |= 1U << 24U;
    }
    char name[64]{};
    if (GetKeyNameTextA(static_cast<LONG>(scan_code), name, static_cast<int>(sizeof(name))) > 0)
        return name;
    return "Key " + std::to_string(key);
}

std::string JumpKeyName(const JumpKey& key)
{
    if (!key.IsValid())
        return "None";
    if (key.IsWheelUp())
        return "Mouse Wheel Up";
    if (key.IsWheelDown())
        return "Mouse Wheel Down";
    return KeyName(key.vkCode);
}

bool AnyBindableKeyDown()
{
    for (int key = 1; key < 256; ++key)
        if ((GetAsyncKeyState(key) & 0x8000) != 0)
            return true;
    return false;
}

void CaptureKeybind(KeybindState& state)
{
    if (!state.listening)
        return;
    if (state.waiting_for_release)
    {
        if (!AnyBindableKeyDown())
            state.waiting_for_release = false;
        return;
    }
    for (int key = 1; key < 256; ++key)
    {
        if ((GetAsyncKeyState(key) & 0x8000) == 0)
            continue;
        if (key == VK_ESCAPE)
            state.key = 0;
        else
            state.key = key;
        state.previous_down = key != VK_ESCAPE;
        state.listening = false;
        return;
    }
}

void CaptureJumpKey(JumpKeySelectorState& state)
{
    if (!state.listening)
        return;

    const float wheel = ImGui::GetIO().MouseWheel;

    if (state.waiting_for_release)
    {
        if (!AnyBindableKeyDown() && wheel == 0.0f)
            state.waiting_for_release = false;
        return;
    }

    // Keyboard keys
    for (int vk = 1; vk < 256; ++vk)
    {
        if ((GetAsyncKeyState(vk) & 0x8000) == 0)
            continue;
        if (vk == VK_ESCAPE)
            state.key = JumpKey{ JumpKeyType::None, 0 };
        else
            state.key = JumpKey{ JumpKeyType::Keyboard, vk };
        state.listening = false;
        return;
    }

    // Mouse wheel (both directions supported)
    if (wheel > 0.5f)
    {
        state.key = JumpKey{ JumpKeyType::MouseWheelUp, 0 };
        state.listening = false;
    }
    else if (wheel < -0.5f)
    {
        state.key = JumpKey{ JumpKeyType::MouseWheelDown, 0 };
        state.listening = false;
    }
}

void DrawKeybindPopup(KeybindState& state, const ImVec4& accent, bool show_mode = true)
{
    if (ImGui::IsPopupOpen("##keybind_popup") && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
    {
        state.key = 0;
        state.listening = false;
        state.previous_down = false;
    }
    CaptureKeybind(state);

    ImGui::SetNextWindowSizeConstraints(ImVec2(190.0f, 0.0f), ImVec2(190.0f, 260.0f));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, g_popup_background_color);
    ImGui::PushStyleColor(ImGuiCol_Border, g_line_color);
    ImGui::PushStyleColor(ImGuiCol_Button, g_control_background_color);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, LiftColor(g_control_background_color, 0.03f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, LiftColor(g_control_background_color, 0.05f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(9.0f, 9.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 7.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
    if (ImGui::BeginPopup("##keybind_popup", ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar))
    {
        ImGui::TextColored(accent, "Keybind");
        const std::string key_name = state.listening ? "Press a key..." : KeyName(state.key);
        if (ui::Button(key_name.c_str(), ImVec2(172.0f, 31.0f), accent))
        {
            state.listening = true;
            state.waiting_for_release = true;
        }

        if (show_mode)
        {
            ImGui::TextDisabled("Mode");
            constexpr const char* modes[] = { "Hold", "Toggle", "Always" };
            ImVec2 mode_min{}, mode_max{};
            if (BeginStyledCombo("##mode_combo", modes[static_cast<int>(state.mode)], accent,
                mode_min, mode_max, 172.0f))
            {
                for (int index = 0; index < IM_ARRAYSIZE(modes); ++index)
                {
                    ImGui::PushID(index);
                    if (ComboOption("##mode", modes[index], static_cast<int>(state.mode) == index, accent, false))
                    {
                        state.mode = static_cast<KeybindMode>(index);
                        state.previous_down = false;
                        PlayMenuSound(MenuSound::Select);
                        ImGui::CloseCurrentPopup();
                    }
                    ImGui::PopID();
                }
                EndStyledCombo();
            }
        }
        ImGui::Dummy(ImVec2(0.0f, 6.0f));
        ImGui::TextDisabled("ESC to clear");
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(4);
    ImGui::PopStyleColor(5);
}

void DrawCheckboxIcon(ImDrawList* draw_list, CheckboxIcon icon, ImVec2 center, ImU32 color)
{
    const char* glyph = nullptr;
    float size = 14.0f;
    switch (icon)
    {
    case CheckboxIcon::Info:
        glyph = "\xef\x81\x9a"; // Font Awesome: circle-info
        size = 13.5f;
        break;
    case CheckboxIcon::Warning:
        glyph = "\xef\x81\xb1"; // Font Awesome: triangle-exclamation
        break;
    case CheckboxIcon::Danger:
        glyph = "\xef\x81\xaa"; // Font Awesome: circle-exclamation
        break;
    case CheckboxIcon::None:
    default:
        return;
    }

    ImFont* font = ImGui::GetFont();
    const ImVec2 glyph_size = font->CalcTextSizeA(size, 1000.0f, 0.0f, glyph);
    draw_list->AddText(
        font,
        size,
        ImVec2(center.x - glyph_size.x * 0.5f, center.y - glyph_size.y * 0.5f),
        color,
        glyph);
}
}

void SetAnimationsEnabled(bool enabled) { g_animations_enabled = enabled; }
void SetMuted(bool muted) { g_muted = muted; }

bool Checkbox(const char* label, bool* value, const ImVec4& accent,
    CheckboxIcon icon, const char* description, int* key, int* mode,
    const char* featureName)
{
    ImGui::PushID(label);
    constexpr float width = 32.0f, height = 18.0f, knob_size = 11.0f;
    const ImVec2 row_position = ImGui::GetCursorScreenPos();
    const float row_width = std::min(ImGui::GetContentRegionAvail().x, 214.0f);
    const ImVec2 position(row_position.x + row_width - width, row_position.y);
    ImGui::InvisibleButton("##toggle", ImVec2(row_width, height));
    const ImGuiID checkbox_id = ImGui::GetItemID();
    const bool hovered = ImGui::IsItemHovered();
    const bool pressed = ImGui::IsItemClicked();
    const bool right_clicked = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right);
    KeybindState& keybind = g_keybind_states[checkbox_id];

    // Global checkbox keybind registry: every checkbox can have a keybind + mode.
    // The registry is the source of truth. Optional key/mode pointers are kept
    // in sync so legacy feature code that reads from g_Settings keeps working.
    const std::string registryKey = featureName ? featureName : std::to_string(checkbox_id);
    CheckboxKeybindData* reg = g_CheckboxKeybindRegistry.Get(registryKey);
    if (reg)
    {
        if (!keybind.listening)
        {
            keybind.key = (reg->key > 0) ? reg->key : 0;
            keybind.mode = static_cast<KeybindMode>(std::clamp(reg->mode, 0, 2));
        }
    }
    else if (key != nullptr)
    {
        // First encounter: seed from legacy Settings values.
        keybind.key = (*key > 0) ? *key : 0;
        keybind.mode = mode
            ? static_cast<KeybindMode>(std::clamp(*mode, 0, 2))
            : KeybindMode::Hold;
    }



    if (pressed)
    {
        *value = !*value;
        PlayMenuSound(*value ? MenuSound::ToggleOn : MenuSound::ToggleOff);
    }
    if (right_clicked)
        ImGui::OpenPopup("##keybind_popup");

    ToggleAnimation& animation = g_toggle_animations[checkbox_id];
    const float target = *value ? 1.0f : 0.0f;
    animation.value = g_animations_enabled
        ? animation.value + (target - animation.value) * std::min(ImGui::GetIO().DeltaTime * 10.0f, 1.0f)
        : target;
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    draw_list->AddRectFilled(position, ImVec2(position.x + width, position.y + height),
        ImGui::ColorConvertFloat4ToU32(g_checkbox_background_color), 3.5f);
    const float padding = (height - knob_size) * 0.5f;
    const float knob_x = position.x + padding + (width - padding * 2.0f - knob_size) * animation.value;
    const ImVec2 center(knob_x + knob_size * 0.5f, position.y + height * 0.5f);
    const ImVec4 knob_color = Lerp(g_checkbox_knob_color, g_checkbox_active_color, animation.value);
    draw_list->AddCircleFilled(center, knob_size * 0.5f,
        ImGui::ColorConvertFloat4ToU32(knob_color), 16);
    const float delta = std::fabs(target - animation.value);
    if (pressed || delta > 0.008f)
        SpawnParticles(animation.particles, center,
            ImGui::ColorConvertFloat4ToU32(
                *value ? g_particle_color : g_checkbox_disabled_particle_color),
            pressed ? 18 : 2 + static_cast<int>(delta * 5.0f));
    UpdateParticles(animation.particles, draw_list);
    const float text_y = row_position.y + (height - ImGui::GetFontSize()) * 0.5f;
    ImU32 icon_color = ImGui::ColorConvertFloat4ToU32(g_icon_color);
    if (icon == CheckboxIcon::Warning)
        icon_color = IM_COL32(245, 196, 81, 255);
    else if (icon == CheckboxIcon::Danger)
        icon_color = IM_COL32(255, 77, 90, 255);
    if (icon != CheckboxIcon::None)
    {
        DrawCheckboxIcon(draw_list, icon, ImVec2(position.x - 13.0f, row_position.y + height * 0.5f),
            icon_color);
    }
    draw_list->AddText(ImVec2(row_position.x, text_y),
        ImGui::ColorConvertFloat4ToU32(g_normal_color), label);
    if (keybind.key != 0 || keybind.mode == KeybindMode::Always)
    {
        const std::string binding_text = keybind.mode == KeybindMode::Always ? "Always" : KeyName(keybind.key);
        const ImVec2 binding_size = ImGui::CalcTextSize(binding_text.c_str());
        const float icon_space = icon == CheckboxIcon::None ? 0.0f : 25.0f;
        draw_list->AddText(
            ImVec2(position.x - icon_space - binding_size.x - 9.0f, text_y),
            ImGui::ColorConvertFloat4ToU32(g_inactive_color), binding_text.c_str());
    }
    const ImVec2 icon_center(position.x - 13.0f, row_position.y + height * 0.5f);
    const bool icon_hovered = icon != CheckboxIcon::None && ImGui::IsMouseHoveringRect(
        ImVec2(icon_center.x - 8.0f, icon_center.y - 8.0f),
        ImVec2(icon_center.x + 8.0f, icon_center.y + 8.0f));
    if (description != nullptr && description[0] != '\0' && icon_hovered &&
        ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort) && !ImGui::IsPopupOpen("##keybind_popup"))
    {
        ImGui::PushStyleColor(ImGuiCol_PopupBg, g_popup_background_color);
        ImGui::PushStyleColor(ImGuiCol_Border, g_line_color);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 6.0f);
        ImGui::BeginTooltip();
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(icon_color), "%s", label);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 245.0f);
        ImGui::TextColored(g_inactive_color, "%s", description);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
    }
    const bool was_listening = keybind.listening;
    DrawKeybindPopup(keybind, accent, true);

    // If a key was just bound/unbound through the popup, mark previous_down
    // so ApplyAll doesn't treat the still-held key as a fresh toggle edge.
    if (was_listening && !keybind.listening)
    {
        CheckboxKeybindData* reg = g_CheckboxKeybindRegistry.Get(registryKey);
        if (reg)
            reg->previous_down = true;
    }

    if (key != nullptr && !keybind.listening)
        *key = keybind.key;
    if (mode != nullptr)
        *mode = static_cast<int>(keybind.mode);

    // Persist this checkbox's keybind in the global registry.
    g_CheckboxKeybindRegistry.Set(registryKey, featureName ? featureName : label,
        *value, keybind.key, static_cast<int>(keybind.mode), value);

    FinishWidgetRow(row_position, height);
    ImGui::PopID();
    return pressed;
}

bool ColorPicker(const char* label, ImVec4* color, const ImVec4& accent)
{
    ImGui::PushID(label);
    const float row_width = std::min(ImGui::GetContentRegionAvail().x, 214.0f);
    constexpr float height = 22.0f;
    constexpr float swatch_width = 32.0f;
    const ImVec2 row_position = ImGui::GetCursorScreenPos();
    const ImVec2 swatch_min(row_position.x + row_width - swatch_width, row_position.y);
    const ImVec2 swatch_max(swatch_min.x + swatch_width, swatch_min.y + height);

    ImGui::SetCursorScreenPos(swatch_min);
    ImGui::InvisibleButton("##swatch", ImVec2(swatch_width, height));
    const bool hovered = ImGui::IsItemHovered();
    if (ImGui::IsItemClicked())
    {
        ImGui::OpenPopup("##color_popup");
        PlayMenuSound(MenuSound::ComboOpen);
    }

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImU32 border = ImGui::IsPopupOpen("##color_popup")
        ? ImGui::ColorConvertFloat4ToU32(accent)
        : ImGui::ColorConvertFloat4ToU32(
            hovered ? LiftColor(g_line_color, 0.09f) : g_line_color);
    DrawAlphaPreview(draw_list, swatch_min, swatch_max, *color, 5.0f);
    draw_list->AddRect(swatch_min, swatch_max, border, 5.0f, ImDrawFlags_None,
        ImGui::IsPopupOpen("##color_popup") ? 1.5f : 1.0f);
    draw_list->AddText(
        ImVec2(row_position.x, row_position.y + (height - ImGui::GetFontSize()) * 0.5f),
        ImGui::ColorConvertFloat4ToU32(g_normal_color), label);

    bool changed = false;
    const float popup_below_y = row_position.y + height + 5.0f;
    ImGui::SetNextWindowPos(ImVec2(row_position.x, popup_below_y), ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(ImVec2(208.0f, 0.0f), ImVec2(208.0f, 325.0f));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, g_popup_background_color);
    ImGui::PushStyleColor(ImGuiCol_Border, g_line_color);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, g_control_background_color);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, LiftColor(g_control_background_color, 0.03f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, LiftColor(g_control_background_color, 0.05f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(9.0f, 9.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 7.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
    if (ImGui::BeginPopup("##color_popup", ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar))
    {
        ImGui::SetNextItemWidth(190.0f);
        if (ImGui::ColorPicker3(
            "##picker",
            &color->x,
            ImGuiColorEditFlags_NoInputs |
            ImGuiColorEditFlags_NoSidePreview |
            ImGuiColorEditFlags_NoSmallPreview |
            ImGuiColorEditFlags_NoLabel |
            ImGuiColorEditFlags_NoOptions |
            ImGuiColorEditFlags_NoTooltip |
            ImGuiColorEditFlags_PickerHueWheel |
            ImGuiColorEditFlags_InputRGB))
        {
            changed = true;
            PlayMenuSound(MenuSound::Slider, 70);
        }

        float opacity = std::clamp(color->w, 0.0f, 1.0f) * 100.0f;
        if (SliderFloat("Opacity", &opacity, 0.0f, 100.0f, accent, "%.0f"))
        {
            color->w = opacity / 100.0f;
            changed = true;
        }

        ImGui::Dummy(ImVec2(0.0f, 3.0f));
        const int red = static_cast<int>(std::clamp(color->x, 0.0f, 1.0f) * 255.0f + 0.5f);
        const int green = static_cast<int>(std::clamp(color->y, 0.0f, 1.0f) * 255.0f + 0.5f);
        const int blue = static_cast<int>(std::clamp(color->z, 0.0f, 1.0f) * 255.0f + 0.5f);
        const int alpha = static_cast<int>(std::clamp(color->w, 0.0f, 1.0f) * 255.0f + 0.5f);
        char hexadecimal[10]{};
        std::snprintf(hexadecimal, sizeof(hexadecimal), "#%02X%02X%02X%02X", red, green, blue, alpha);

        constexpr float preview_width = 122.0f;
        constexpr float button_size = 28.0f;
        constexpr float button_gap = 6.0f;
        const ImVec2 controls_start = ImGui::GetCursorScreenPos();
        ImDrawList* popup_draw_list = ImGui::GetWindowDrawList();

        ImGui::InvisibleButton("##hex_preview", ImVec2(preview_width, button_size));
        popup_draw_list->AddRectFilled(
            controls_start,
            ImVec2(controls_start.x + preview_width, controls_start.y + button_size),
            ImGui::ColorConvertFloat4ToU32(g_control_background_color), 5.0f);
        popup_draw_list->AddRect(
            controls_start,
            ImVec2(controls_start.x + preview_width, controls_start.y + button_size),
            ImGui::ColorConvertFloat4ToU32(g_line_color), 5.0f);
        DrawAlphaPreview(popup_draw_list,
            ImVec2(controls_start.x + 8.0f, controls_start.y + button_size * 0.5f - 6.0f),
            ImVec2(controls_start.x + 20.0f, controls_start.y + button_size * 0.5f + 6.0f),
            *color, 6.0f);
        popup_draw_list->AddText(
            ImVec2(controls_start.x + 26.0f, controls_start.y + (button_size - ImGui::GetFontSize()) * 0.5f),
            ImGui::ColorConvertFloat4ToU32(g_normal_color), hexadecimal);

        ImGui::SameLine(0.0f, button_gap);
        const ImVec2 copy_min = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("##copy_hex", ImVec2(button_size, button_size));
        const bool copy_hovered = ImGui::IsItemHovered();
        if (copy_hovered)
            ImGui::SetTooltip("Copy HEX");
        if (ImGui::IsItemClicked())
        {
            ImGui::SetClipboardText(hexadecimal);
            PlayMenuSound(MenuSound::Select);
        }
        popup_draw_list->AddRectFilled(copy_min,
            ImVec2(copy_min.x + button_size, copy_min.y + button_size),
            ImGui::ColorConvertFloat4ToU32(copy_hovered
                ? LiftColor(g_control_background_color, 0.03f) : g_control_background_color), 5.0f);
        const ImU32 copy_color = copy_hovered
            ? ImGui::ColorConvertFloat4ToU32(accent) : ImGui::ColorConvertFloat4ToU32(g_icon_color);
        popup_draw_list->AddRect(ImVec2(copy_min.x + 9.0f, copy_min.y + 7.0f),
            ImVec2(copy_min.x + 18.0f, copy_min.y + 16.0f), copy_color, 2.0f, ImDrawFlags_None, 1.2f);
        popup_draw_list->AddRect(ImVec2(copy_min.x + 6.0f, copy_min.y + 10.0f),
            ImVec2(copy_min.x + 15.0f, copy_min.y + 19.0f), copy_color, 2.0f, ImDrawFlags_None, 1.2f);

        ImGui::SameLine(0.0f, button_gap);
        const ImVec2 paste_min = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("##paste_hex", ImVec2(button_size, button_size));
        const bool paste_hovered = ImGui::IsItemHovered();
        if (paste_hovered)
            ImGui::SetTooltip("Paste HEX");
        if (ImGui::IsItemClicked())
        {
            const char* clipboard = ImGui::GetClipboardText();
            if (clipboard != nullptr)
            {
                while (*clipboard == ' ' || *clipboard == '\t' || *clipboard == '\r' || *clipboard == '\n')
                    ++clipboard;
                if (*clipboard == '#')
                    ++clipboard;
                unsigned int pasted_red = 0, pasted_green = 0, pasted_blue = 0, pasted_alpha = 255;
                const int components = sscanf_s(clipboard, "%2x%2x%2x%2x",
                    &pasted_red, &pasted_green, &pasted_blue, &pasted_alpha);
                if (components >= 3)
                {
                    color->x = static_cast<float>(pasted_red) / 255.0f;
                    color->y = static_cast<float>(pasted_green) / 255.0f;
                    color->z = static_cast<float>(pasted_blue) / 255.0f;
                    if (components == 4)
                        color->w = static_cast<float>(pasted_alpha) / 255.0f;
                    changed = true;
                    PlayMenuSound(MenuSound::Select);
                }
            }
        }
        popup_draw_list->AddRectFilled(paste_min,
            ImVec2(paste_min.x + button_size, paste_min.y + button_size),
            ImGui::ColorConvertFloat4ToU32(paste_hovered
                ? LiftColor(g_control_background_color, 0.03f) : g_control_background_color), 5.0f);
        const ImU32 paste_color = paste_hovered
            ? ImGui::ColorConvertFloat4ToU32(accent) : ImGui::ColorConvertFloat4ToU32(g_icon_color);
        popup_draw_list->AddRect(ImVec2(paste_min.x + 7.0f, paste_min.y + 8.0f),
            ImVec2(paste_min.x + 21.0f, paste_min.y + 21.0f), paste_color, 2.0f, ImDrawFlags_None, 1.2f);
        popup_draw_list->AddRectFilled(ImVec2(paste_min.x + 11.0f, paste_min.y + 6.0f),
            ImVec2(paste_min.x + 17.0f, paste_min.y + 10.0f), paste_color, 2.0f);
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(4);
    ImGui::PopStyleColor(5);

    FinishWidgetRow(row_position, height);
    ImGui::PopID();
    return changed;
}

bool SliderFloat(const char* label, float* value, float minimum, float maximum,
    const ImVec4& accent, const char* format)
{
    ImGui::PushID(label);
    ImGui::TextColored(g_normal_color, "%s", label);
    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float total_width = std::min(ImGui::GetContentRegionAvail().x, 230.0f);
    constexpr float height = 20.0f, knob_radius = 6.0f;

    // Size the value input to fit the formatted maximum (including units)
    char value_buf[64];
    std::snprintf(value_buf, sizeof(value_buf), format ? format : "%.2f", maximum);
    const float value_text_width = ImGui::CalcTextSize(value_buf).x;
    constexpr float input_min_width = 33.0f;
    constexpr float input_max_width = 90.0f;
    constexpr float input_spacing = 6.0f;
    const float input_width = std::clamp(value_text_width + 16.0f, input_min_width, input_max_width);
    const float width = std::max(total_width - input_width - input_spacing, 50.0f);

    ImGui::InvisibleButton("##slider", ImVec2(width, height));
    bool changed = false;
    if (ImGui::IsItemActive())
    {
        const float amount = std::clamp(
            (ImGui::GetIO().MousePos.x - position.x - knob_radius) / (width - knob_radius * 2.0f), 0.0f, 1.0f);
        const float new_value = minimum + (maximum - minimum) * amount;
        changed = new_value != *value;
        *value = new_value;
        if (changed)
            PlayMenuSound(MenuSound::Slider, 70);
    }

    SliderAnimation& animation = g_slider_animations[ImGui::GetItemID()];
    const float target = (*value - minimum) / (maximum - minimum);
    if (animation.value < 0.0f)
        animation.value = target;
    const float delta = target - animation.value;
    if (std::fabs(delta) > 0.004f)
        animation.direction = delta > 0.0f ? 1 : -1;
    animation.value = g_animations_enabled
        ? animation.value + delta * std::min(ImGui::GetIO().DeltaTime * 14.0f, 1.0f)
        : target;

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const float center_y = position.y + height * 0.5f;
    const float start_x = position.x + knob_radius;
    const float end_x = position.x + width - knob_radius;
    const float knob_x = start_x + (end_x - start_x) * animation.value;
    const ImU32 accent_color = ImGui::ColorConvertFloat4ToU32(g_slider_active_color);
    draw_list->AddRectFilled(ImVec2(start_x, center_y - 1.5f), ImVec2(end_x, center_y + 1.5f),
        ImGui::ColorConvertFloat4ToU32(g_slider_background_color), 1.5f);
    draw_list->AddRectFilled(ImVec2(start_x, center_y - 1.5f), ImVec2(knob_x, center_y + 1.5f),
        accent_color, 1.5f);
    draw_list->AddCircleFilled(ImVec2(knob_x, center_y),
        knob_radius + (ImGui::IsItemActive() ? 1.5f : 0.0f), accent_color, 24);
    draw_list->AddCircleFilled(ImVec2(knob_x, center_y),
        knob_radius - 2.5f + (ImGui::IsItemActive() ? 1.0f : 0.0f),
        ImGui::ColorConvertFloat4ToU32(g_slider_knob_color), 20);
    const float motion = std::fabs(delta) * (end_x - start_x);
    if (motion > 0.3f)
        SpawnParticles(animation.particles, ImVec2(knob_x, center_y),
            ImGui::ColorConvertFloat4ToU32(g_particle_color),
            std::min(5 + static_cast<int>(motion * 0.18f), 14));
    UpdateParticles(animation.particles, draw_list);

    ImGui::SameLine(0.0f, input_spacing);
    ImGui::SetNextItemWidth(input_width);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, g_control_background_color);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
    if (ImGui::InputFloat("##value", value, 0.0f, 0.0f, format))
    {
        *value = std::clamp(*value, minimum, maximum);
        changed = true;
    }
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    FinishWidgetRow(position, height);
    ImGui::PopID();
    return changed;
}

bool SliderInt(const char* label, int* value, int minimum, int maximum,
    const ImVec4& accent, const char* format)
{
    ImGui::PushID(label);
    ImGui::TextColored(g_normal_color, "%s", label);
    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float total_width = std::min(ImGui::GetContentRegionAvail().x, 230.0f);
    constexpr float height = 20.0f, knob_radius = 6.0f;

    // Size the value input to fit the formatted maximum (including units)
    char value_buf[64];
    std::snprintf(value_buf, sizeof(value_buf), format ? format : "%.2f", maximum);
    const float value_text_width = ImGui::CalcTextSize(value_buf).x;
    constexpr float input_min_width = 33.0f;
    constexpr float input_max_width = 90.0f;
    constexpr float input_spacing = 6.0f;
    const float input_width = std::clamp(value_text_width + 16.0f, input_min_width, input_max_width);
    const float width = std::max(total_width - input_width - input_spacing, 50.0f);

    ImGui::InvisibleButton("##slider", ImVec2(width, height));
    bool changed = false;
    if (ImGui::IsItemActive())
    {
        const float amount = std::clamp(
            (ImGui::GetIO().MousePos.x - position.x - knob_radius) / (width - knob_radius * 2.0f), 0.0f, 1.0f);
        const int new_value = minimum + static_cast<int>(std::round((maximum - minimum) * amount));
        changed = new_value != *value;
        *value = new_value;
        if (changed)
            PlayMenuSound(MenuSound::Slider, 70);
    }

    SliderAnimation& animation = g_slider_animations[ImGui::GetItemID()];
    const float target = static_cast<float>(*value - minimum) / static_cast<float>(maximum - minimum);
    if (animation.value < 0.0f)
        animation.value = target;
    const float delta = target - animation.value;
    if (std::fabs(delta) > 0.004f)
        animation.direction = delta > 0.0f ? 1 : -1;
    animation.value = g_animations_enabled
        ? animation.value + delta * std::min(ImGui::GetIO().DeltaTime * 14.0f, 1.0f)
        : target;

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const float center_y = position.y + height * 0.5f;
    const float start_x = position.x + knob_radius;
    const float end_x = position.x + width - knob_radius;
    const float knob_x = start_x + (end_x - start_x) * animation.value;
    const ImU32 accent_color = ImGui::ColorConvertFloat4ToU32(g_slider_active_color);
    draw_list->AddRectFilled(ImVec2(start_x, center_y - 1.5f), ImVec2(end_x, center_y + 1.5f),
        ImGui::ColorConvertFloat4ToU32(g_slider_background_color), 1.5f);
    draw_list->AddRectFilled(ImVec2(start_x, center_y - 1.5f), ImVec2(knob_x, center_y + 1.5f),
        accent_color, 1.5f);
    draw_list->AddCircleFilled(ImVec2(knob_x, center_y),
        knob_radius + (ImGui::IsItemActive() ? 1.5f : 0.0f), accent_color, 24);
    draw_list->AddCircleFilled(ImVec2(knob_x, center_y),
        knob_radius - 2.5f + (ImGui::IsItemActive() ? 1.0f : 0.0f),
        ImGui::ColorConvertFloat4ToU32(g_slider_knob_color), 20);
    const float motion = std::fabs(delta) * (end_x - start_x);
    if (motion > 0.3f)
        SpawnParticles(animation.particles, ImVec2(knob_x, center_y),
            ImGui::ColorConvertFloat4ToU32(g_particle_color),
            std::min(5 + static_cast<int>(motion * 0.18f), 14));
    UpdateParticles(animation.particles, draw_list);

    ImGui::SameLine(0.0f, input_spacing);
    ImGui::SetNextItemWidth(input_width);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, g_control_background_color);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
    if (ImGui::InputInt("##value", value, 0, 0))
    {
        *value = std::clamp(*value, minimum, maximum);
        changed = true;
    }
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    FinishWidgetRow(position, height);
    ImGui::PopID();
    return changed;
}

bool Combo(const char* label, int* value, const char* const items[], int count,
    const ImVec4& accent)
{
    ImGui::PushID(label);
    ImGui::TextColored(g_normal_color, "%s", label);
    const char* preview = *value >= 0 && *value < count ? items[*value] : "Select...";
    ImVec2 field_min{}, field_max{};
    bool changed = false;
    if (BeginStyledCombo("##combo", preview, accent, field_min, field_max))
    {
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 4.0f));
        const float item_height = 31.0f + 4.0f;
        const float total_height = static_cast<float>(count) * item_height - 4.0f;
        constexpr float max_visible_height = 220.0f;
        const float child_height = std::min(total_height, max_visible_height);
        ImGui::BeginChild("##combo_scroll", ImVec2(0.0f, child_height), ImGuiChildFlags_None);
        for (int index = 0; index < count; ++index)
        {
            const bool selected = *value == index;
            ImGui::PushID(index);
            if (ComboOption("##option", items[index], selected, accent, false))
            {
                *value = index;
                changed = true;
                PlayMenuSound(MenuSound::Select);
                ImGui::CloseCurrentPopup();
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        EndStyledCombo();
    }
    FinishWidgetRow(field_min, field_max.y - field_min.y);
    ImGui::PopID();
    return changed;
}

bool MultiCombo(const char* label, bool values[], const char* const items[], int count,
    const ImVec4& accent)
{
    ImGui::PushID(label);
    ImGui::TextColored(g_normal_color, "%s", label);

    std::string preview;
    int selected_count = 0;
    for (int index = 0; index < count; ++index)
    {
        if (!values[index])
            continue;
        ++selected_count;
        if (!preview.empty())
            preview += ", ";
        preview += items[index];
    }
    if (preview.empty())
        preview = "None";
    if (preview.size() > 27)
        preview = std::to_string(selected_count) + " selected";

    ImVec2 field_min{}, field_max{};
    bool changed = false;
    if (BeginStyledCombo("##multicombo", preview.c_str(), accent, field_min, field_max))
    {
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 4.0f));
        const float item_height = 31.0f + 4.0f;
        const float total_height = static_cast<float>(count) * item_height - 4.0f;
        constexpr float max_visible_height = 220.0f;
        const float child_height = std::min(total_height, max_visible_height);
        ImGui::BeginChild("##combo_scroll", ImVec2(0.0f, child_height), ImGuiChildFlags_None);
        for (int index = 0; index < count; ++index)
        {
            ImGui::PushID(index);
            if (ComboOption("##option", items[index], values[index], accent, true))
            {
                values[index] = !values[index];
                changed = true;
                PlayMenuSound(values[index] ? MenuSound::ToggleOn : MenuSound::ToggleOff);
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        EndStyledCombo();
    }
    FinishWidgetRow(field_min, field_max.y - field_min.y);
    ImGui::PopID();
    return changed;
}

bool Button(const char* label, const ImVec2& requested_size, const ImVec4& accent,
    ButtonStyle style)
{
    const char* visible_label = label;
    if (const char* separator = std::strstr(label, "##"))
    {
        if (separator == label)
            visible_label = "";
    }

    const ImVec2 text_size = ImGui::CalcTextSize(visible_label);
    ImVec2 size = requested_size;
    if (size.x <= 0.0f)
        size.x = text_size.x + 24.0f;
    if (size.y <= 0.0f)
        size.y = 30.0f;

    const ImVec2 minimum = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton(label, size);
    const bool hovered = ImGui::IsItemHovered();
    const bool held = ImGui::IsItemActive();
    const bool clicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);

    ImVec4 base = g_control_background_color;
    ImVec4 hover = LiftColor(base, 0.035f);
    ImVec4 active = LiftColor(base, -0.025f);
    ImVec4 border = g_line_color;
    if (style == ButtonStyle::Primary)
    {
        base = ImVec4(accent.x * 0.72f, accent.y * 0.72f, accent.z * 0.72f, 1.0f);
        hover = ImVec4(accent.x * 0.88f, accent.y * 0.88f, accent.z * 0.88f, 1.0f);
        active = ImVec4(accent.x * 0.60f, accent.y * 0.60f, accent.z * 0.60f, 1.0f);
        border = accent;
    }
    else if (style == ButtonStyle::Danger)
    {
        base = ImVec4(0.30f, 0.075f, 0.075f, 1.0f);
        hover = ImVec4(0.43f, 0.09f, 0.09f, 1.0f);
        active = ImVec4(0.23f, 0.055f, 0.055f, 1.0f);
        border = ImVec4(0.72f, 0.16f, 0.16f, 1.0f);
    }

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImVec2 maximum(minimum.x + size.x, minimum.y + size.y);
    draw_list->AddRectFilled(minimum, maximum,
        ImGui::ColorConvertFloat4ToU32(held ? active : hovered ? hover : base), 5.0f);
    draw_list->AddRect(minimum, maximum, ImGui::ColorConvertFloat4ToU32(border),
        5.0f, ImDrawFlags_None, style == ButtonStyle::Default ? 1.0f : 1.2f);
    if (style == ButtonStyle::Default)
        draw_list->AddRectFilled(ImVec2(minimum.x, minimum.y + 6.0f),
            ImVec2(minimum.x + 2.0f, maximum.y - 6.0f),
            ImGui::ColorConvertFloat4ToU32(accent), 2.0f);
    if (*visible_label != '\0')
    {
        draw_list->AddText(ImVec2(minimum.x + (size.x - text_size.x) * 0.5f,
            minimum.y + (size.y - text_size.y) * 0.5f),
            ImGui::ColorConvertFloat4ToU32(g_normal_color), visible_label);
    }
    if (clicked)
        PlayMenuSound(MenuSound::Select);
    return clicked;
}

bool InputText(const char* label, char* buffer, std::size_t buffer_size,
    const ImVec4& accent, float width, ImGuiInputTextFlags flags)
{
    ImGui::PushID(label);
    const bool hidden_label = label[0] == '#' && label[1] == '#';
    if (!hidden_label)
    {
        ImGui::TextColored(g_normal_color, "%s", label);
        ImGui::Dummy(ImVec2(0.0f, 2.0f));
    }

    width = std::min(width, ImGui::GetContentRegionAvail().x);
    ImGui::SetNextItemWidth(width);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 7.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, g_control_background_color);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, LiftColor(g_control_background_color, 0.03f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, LiftColor(g_control_background_color, 0.05f));
    ImGui::PushStyleColor(ImGuiCol_Border, g_line_color);
    ImGui::PushStyleColor(ImGuiCol_Text, g_normal_color);
    const bool changed = ImGui::InputText("##value", buffer, buffer_size, flags);
    const bool active = ImGui::IsItemActive();
    const ImVec2 field_min = ImGui::GetItemRectMin();
    const ImVec2 field_max = ImGui::GetItemRectMax();
    ImGui::PopStyleColor(5);
    ImGui::PopStyleVar(3);

    if (active)
        ImGui::GetWindowDrawList()->AddRect(field_min, field_max,
            ImGui::ColorConvertFloat4ToU32(accent), 5.0f, ImDrawFlags_None, 1.4f);
    if (!hidden_label)
        FinishWidgetRow(field_min, field_max.y - field_min.y);
    ImGui::PopID();
    return changed;
}

bool SubTabs(const char* id, int* selected, const char* const items[], int count,
    const ImVec4& accent)
{
    if (count <= 0)
        return false;
    if (count == 1)
    {
        *selected = 0;
        return false;
    }

    ImGui::PushID(id);
    *selected = std::clamp(*selected, 0, count - 1);

    if (count > 4)
    {
        const ImVec2 row_origin = ImGui::GetCursorScreenPos();
        const float available_width = ImGui::GetContentRegionAvail().x;
        const float combo_width = available_width;
        ImGui::SetCursorScreenPos(row_origin);

        ImVec2 field_min{}, field_max{};
        bool changed = false;
        if (BeginStyledCombo("##subtab_combo", items[*selected], accent,
            field_min, field_max, combo_width))
        {
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 4.0f));
            for (int index = 0; index < count; ++index)
            {
                ImGui::PushID(index);
                if (ComboOption("##subtab_option", items[index], *selected == index,
                    accent, false))
                {
                    *selected = index;
                    changed = true;
                    PlayMenuSound(MenuSound::Select);
                    ImGui::CloseCurrentPopup();
                }
                ImGui::PopID();
            }
            ImGui::PopStyleVar();
            EndStyledCombo();
        }
        FinishWidgetRow(row_origin, field_max.y - field_min.y);
        ImGui::PopID();
        return changed;
    }

    constexpr float height = 36.0f;
    constexpr float ideal_tab_width = 115.0f;
    const ImVec2 row_origin = ImGui::GetCursorScreenPos();
    const float available_width = ImGui::GetContentRegionAvail().x;
    const float total_width = std::min(available_width, ideal_tab_width * static_cast<float>(count));
    const float tab_width = total_width / static_cast<float>(count);
    const ImVec2 start(row_origin.x + (available_width - total_width) * 0.5f, row_origin.y);
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    draw_list->AddRectFilled(start, ImVec2(start.x + total_width, start.y + height),
        ImGui::ColorConvertFloat4ToU32(LiftColor(g_menu_background_color, -0.012f)), 6.0f);
    draw_list->AddRect(start, ImVec2(start.x + total_width, start.y + height),
        ImGui::ColorConvertFloat4ToU32(g_line_color), 6.0f);

    bool changed = false;
    for (int index = 0; index < count; ++index)
    {
        ImGui::PushID(index);
        const ImVec2 tab_min(start.x + tab_width * index, start.y);
        ImGui::SetCursorScreenPos(tab_min);
        ImGui::InvisibleButton("##subtab", ImVec2(tab_width, height));
        const bool hovered = ImGui::IsItemHovered();
        if (ImGui::IsItemClicked() && *selected != index)
        {
            *selected = index;
            changed = true;
            PlayMenuSound(MenuSound::Select);
        }
        if (*selected == index)
        {
            draw_list->AddRectFilled(
                ImVec2(tab_min.x + 3.0f, tab_min.y + 3.0f),
                ImVec2(tab_min.x + tab_width - 3.0f, tab_min.y + height - 3.0f),
                ImGui::ColorConvertFloat4ToU32(g_control_background_color), 5.0f);
        }
        else if (hovered)
        {
            draw_list->AddRectFilled(
                ImVec2(tab_min.x + 3.0f, tab_min.y + 3.0f),
                ImVec2(tab_min.x + tab_width - 3.0f, tab_min.y + height - 3.0f),
                ImGui::ColorConvertFloat4ToU32(
                    LiftColor(g_control_background_color, 0.018f)), 5.0f);
        }
        const ImVec2 text_size = ImGui::CalcTextSize(items[index]);
        draw_list->AddText(
            ImVec2(tab_min.x + (tab_width - text_size.x) * 0.5f,
                tab_min.y + (height - text_size.y) * 0.5f - 1.0f),
            ImGui::ColorConvertFloat4ToU32(
                *selected == index ? g_normal_color : g_inactive_color),
            items[index]);
        ImGui::PopID();
    }

    const ImGuiID animation_id = ImGui::GetID("##animation");
    SubTabAnimation& animation = g_subtab_animations[animation_id];
    const float target = tab_width * static_cast<float>(*selected);
    if (animation.position < 0.0f)
        animation.position = target;
    animation.position = g_animations_enabled
        ? animation.position + (target - animation.position) * std::min(ImGui::GetIO().DeltaTime * 14.0f, 1.0f)
        : target;
    const float line_padding = 18.0f;
    draw_list->AddRectFilled(
        ImVec2(start.x + animation.position + line_padding, start.y + height - 2.0f),
        ImVec2(start.x + animation.position + tab_width - line_padding, start.y + height),
        ImGui::ColorConvertFloat4ToU32(accent), 2.0f);

    FinishWidgetRow(row_origin, height);
    ImGui::PopID();
    return changed;
}

bool Keybind(const char* label, int* key, int* mode, const ImVec4& accent)
{
    ImGui::PushID(label);
    ImGui::TextColored(g_normal_color, "%s", label);
    const ImVec2 row_position = ImGui::GetCursorScreenPos();
    constexpr float height = 22.0f;

    const ImGuiID keybind_id = ImGui::GetID(label);
    KeybindState& state = g_keybind_states[keybind_id];
    if (!state.listening && state.key != *key)
        state.key = *key;
    if (!state.listening && state.mode != static_cast<KeybindMode>(std::clamp(*mode, 0, 2)))
        state.mode = static_cast<KeybindMode>(std::clamp(*mode, 0, 2));

    const std::string display_key_name = (state.key > 0) ? KeyName(state.key)
        : ((*key > 0) ? KeyName(*key) : "None");
    const char* modes[] = { "Hold", "Toggle", "Always" };
    int current_mode = std::clamp(*mode, 0, 2);

    const int previous_key = state.key;
    const int previous_mode = current_mode;
    bool changed = false;

    const float button_width = std::min(ImGui::GetContentRegionAvail().x, 120.0f);
    if (Button(display_key_name.c_str(), ImVec2(button_width, height + 6.0f), accent))
    {
        state.listening = true;
        state.waiting_for_release = true;
        ImGui::OpenPopup("##keybind_popup");
    }

    CaptureKeybind(state);
    if (state.key != previous_key)
        changed = true;

    ImGui::SetNextWindowSizeConstraints(ImVec2(190.0f, 0.0f), ImVec2(190.0f, 260.0f));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, g_popup_background_color);
    ImGui::PushStyleColor(ImGuiCol_Border, g_line_color);
    ImGui::PushStyleColor(ImGuiCol_Button, g_control_background_color);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, LiftColor(g_control_background_color, 0.03f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, LiftColor(g_control_background_color, 0.05f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(9.0f, 9.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 7.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
    if (ImGui::BeginPopup("##keybind_popup", ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar))
    {
        ImGui::TextColored(accent, "Keybind");
        const std::string popup_key_name = state.listening ? "Press a key..." : KeyName(state.key);
        if (Button(popup_key_name.c_str(), ImVec2(172.0f, 31.0f), accent))
        {
            state.listening = true;
            state.waiting_for_release = true;
        }

        ImGui::TextDisabled("Mode");
        ImVec2 mode_min{}, mode_max{};
        if (BeginStyledCombo("##mode_combo", modes[current_mode], accent,
            mode_min, mode_max, 172.0f))
        {
            for (int index = 0; index < 3; ++index)
            {
                ImGui::PushID(index);
                if (ComboOption("##mode", modes[index], current_mode == index, accent, false))
                {
                    current_mode = index;
                    *mode = index;
                    state.mode = static_cast<KeybindMode>(index);
                    state.previous_down = false;
                    changed = true;
                    PlayMenuSound(MenuSound::Select);
                    ImGui::CloseCurrentPopup();
                }
                ImGui::PopID();
            }
            EndStyledCombo();
        }
        ImGui::Dummy(ImVec2(0.0f, 6.0f));
        ImGui::TextDisabled("ESC to clear");
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(4);
    ImGui::PopStyleColor(5);

    *key = state.key;
    *mode = current_mode;

    if (current_mode != previous_mode)
        changed = true;

    FinishWidgetRow(row_position, height);
    ImGui::PopID();
    return changed;
}

bool JumpKeySelector(const char* label, JumpKey* key, const ImVec4& accent)
{
    ImGui::PushID(label);
    ImGui::TextColored(g_normal_color, "%s", label);
    const ImVec2 row_position = ImGui::GetCursorScreenPos();
    constexpr float height = 22.0f;

    const ImGuiID selector_id = ImGui::GetID(label);
    JumpKeySelectorState& state = g_jumpkey_states[selector_id];
    if (!state.listening && (state.key.type != key->type || state.key.vkCode != key->vkCode))
        state.key = *key;

    const std::string display_name = JumpKeyName(state.key);
    const JumpKey previous_key = state.key;

    const float button_width = std::min(ImGui::GetContentRegionAvail().x, 120.0f);
    if (Button(display_name.c_str(), ImVec2(button_width, height + 6.0f), accent))
    {
        state.listening = true;
        state.waiting_for_release = true;
        ImGui::OpenPopup("##jumpkey_popup");
    }

    ImGui::SetNextWindowSizeConstraints(ImVec2(190.0f, 0.0f), ImVec2(190.0f, 200.0f));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, g_popup_background_color);
    ImGui::PushStyleColor(ImGuiCol_Border, g_line_color);
    ImGui::PushStyleColor(ImGuiCol_Button, g_control_background_color);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, LiftColor(g_control_background_color, 0.03f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, LiftColor(g_control_background_color, 0.05f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(9.0f, 9.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 7.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);

    bool changed = false;
    if (ImGui::BeginPopup("##jumpkey_popup", ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
    {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        {
            state.key = JumpKey{ JumpKeyType::None, 0 };
            state.listening = false;
        }

        CaptureJumpKey(state);

        ImGui::TextColored(accent, "Jump Key");
        const std::string popup_name = state.listening ? "Press a key or scroll..." : JumpKeyName(state.key);
        if (Button(popup_name.c_str(), ImVec2(172.0f, 31.0f), accent))
        {
            state.listening = true;
            state.waiting_for_release = true;
        }

        ImGui::Dummy(ImVec2(0.0f, 6.0f));
        ImGui::TextDisabled("ESC to clear");
        ImGui::EndPopup();
    }
    else
    {
        state.listening = false;
        state.waiting_for_release = false;
    }

    ImGui::PopStyleVar(4);
    ImGui::PopStyleColor(5);

    if (state.key.type != previous_key.type || state.key.vkCode != previous_key.vkCode)
        changed = true;

    *key = state.key;
    FinishWidgetRow(row_position, height);
    ImGui::PopID();
    return changed;
}
} // namespace ui
