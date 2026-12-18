#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

#include "../json.hpp"

struct CheckboxKeybindData {
    std::string label;
    int key = 0;        // virtual-key code
    int mode = 0;       // 0 = Hold, 1 = Toggle, 2 = Always
    bool enabled = false;   // manual on/off state (checkbox toggle)
    bool active = false;    // effective state after applying keybind/mode
    bool* valuePtr = nullptr;   // live pointer to the bound bool (optional)
    bool previous_down = false; // for toggle edge detection
};

class CheckboxKeybindRegistry {
public:
    static CheckboxKeybindRegistry& Get();

    // Called by ui::Checkbox every frame. The key is the feature name when
    // available, otherwise the ImGuiID of the checkbox as a string.
    CheckboxKeybindData* Get(const std::string& key);
    const CheckboxKeybindData* Get(const std::string& key) const;

    // Update the registry with the current checkbox state.
    void Set(const std::string& key, const char* label, bool enabled, int keycode, int mode, bool* valuePtr = nullptr);

    // Bind a feature pointer so keybinds work even before the checkbox is rendered.
    // If an entry with this key already exists (e.g. loaded from config), the pointer
    // is attached to it; otherwise a placeholder entry is created.
    void BindFeature(const char* featureName, bool* valuePtr);

    // Apply keybind logic to all registered bool pointers, independent of UI rendering.
    void ApplyAll();

    // Bind all known feature pointers so keybinds work before their tabs are opened.
    void BindAllFeatures();

    // Move entries saved under numeric ImGuiID keys to their feature-name key
    // so old configs keep working after switching to feature-name registry keys.
    void MigrateLegacyEntries();

    void Load(const nlohmann::json& config);
    void Save(nlohmann::json& config) const;

    const std::unordered_map<std::string, CheckboxKeybindData>& All() const { return data_; }

private:
    std::unordered_map<std::string, CheckboxKeybindData> data_;
};

#define g_CheckboxKeybindRegistry CheckboxKeybindRegistry::Get()

// Returns the effective active state of a named feature (manual on && keybind active).
inline bool IsCheckboxFeatureActive(const char* featureName) {
    const auto* reg = g_CheckboxKeybindRegistry.Get(featureName);
    if (!reg) return false;
    return reg->enabled && reg->active;
}
