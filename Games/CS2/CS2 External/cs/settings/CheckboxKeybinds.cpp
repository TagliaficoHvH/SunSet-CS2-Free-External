#include "CheckboxKeybinds.h"

#include "../json.hpp"
#include "../settings/Settings.h"
#include <Windows.h>
#include <algorithm>

using json = nlohmann::json;

CheckboxKeybindRegistry& CheckboxKeybindRegistry::Get() {
    static CheckboxKeybindRegistry instance;
    return instance;
}

CheckboxKeybindData* CheckboxKeybindRegistry::Get(const std::string& key) {
    auto it = data_.find(key);
    if (it != data_.end())
        return &it->second;
    return nullptr;
}

const CheckboxKeybindData* CheckboxKeybindRegistry::Get(const std::string& key) const {
    auto it = data_.find(key);
    if (it != data_.end())
        return &it->second;
    return nullptr;
}

void CheckboxKeybindRegistry::Set(const std::string& key, const char* label, bool enabled, int keycode, int mode, bool* valuePtr) {
    auto& entry = data_[key];
    if (label)
        entry.label = label;
    entry.key = keycode;
    entry.mode = mode;
    entry.enabled = enabled;
    if (valuePtr)
        entry.valuePtr = valuePtr;
}

void CheckboxKeybindRegistry::BindFeature(const char* featureName, bool* valuePtr) {
    if (!featureName || !featureName[0] || !valuePtr)
        return;

    auto& entry = data_[featureName];
    if (entry.label.empty())
        entry.label = featureName;
    entry.valuePtr = valuePtr;
}

void CheckboxKeybindRegistry::BindAllFeatures() {
    BindFeature("Aimbot", &g_Settings.aimbot.enabled);
    BindFeature("Triggerbot", &g_Settings.triggerbot.enabled);
    BindFeature("Auto Knife", &g_Settings.autoKnife.enabled);
    BindFeature("Auto Zeus", &g_Settings.autoZeus.enabled);
    BindFeature("Semi-Rage", &g_Settings.semiRage.enabled);
    BindFeature("Auto-Peek", &g_Settings.semiRage.autoPeek);
    BindFeature("Quick Switch", &g_Settings.smartWeapons.quickSwitch.enabled);
    BindFeature("Fast Reload", &g_Settings.smartWeapons.fastReload.enabled);
    BindFeature("BunnyHop", &g_Settings.bhop.enabled);
    BindFeature("JumpThrow", &g_Settings.misc.jumpThrow);
    BindFeature("EdgeJump", &g_Settings.edgeJump.enabled);
    BindFeature("Grenade Pred", &g_Settings.grenadePred.enabled);
}

void CheckboxKeybindRegistry::MigrateLegacyEntries() {
    std::vector<std::string> keysToMigrate;
    for (const auto& [key, data] : data_) {
        if (data.valuePtr)
            continue; // already bound to a feature-name key
        if (data.label.empty())
            continue;
        // If another entry exists with this label as key, it's the bound feature entry.
        if (data_.find(data.label) != data_.end())
            keysToMigrate.push_back(key);
    }

    for (const auto& oldKey : keysToMigrate) {
        auto it = data_.find(oldKey);
        if (it == data_.end())
            continue;
        auto& target = data_[it->second.label];
        target.key = it->second.key;
        target.mode = it->second.mode;
        target.enabled = it->second.enabled;
        // valuePtr is already set by BindAllFeatures.
        data_.erase(it);
    }
}

void CheckboxKeybindRegistry::ApplyAll() {
    for (auto& [key, data] : data_) {
        // Manual master switch is off -> feature is inactive.
        if (!data.enabled) {
            data.active = false;
            data.previous_down = false;
            continue;
        }

        if (data.mode == 2) { // Always
            data.active = true;
            data.previous_down = false;
            continue;
        }

        if (data.key == 0) {
            data.active = false;
            data.previous_down = false;
            continue;
        }

        const bool down = (GetAsyncKeyState(data.key) & 0x8000) != 0;

        if (data.mode == 0) { // Hold
            data.active = down;
        }
        else if (data.mode == 1) { // Toggle
            if (down && !data.previous_down)
                data.active = !data.active;
        }

        data.previous_down = down;
    }
}

void CheckboxKeybindRegistry::Load(const nlohmann::json& config) {
    data_.clear();
    if (!config.contains("checkboxKeybinds") || !config["checkboxKeybinds"].is_object())
        return;

    const auto& binds = config["checkboxKeybinds"];
    for (auto it = binds.begin(); it != binds.end(); ++it) {
        try {
            const std::string key = it.key();
            const auto& value = it.value();
            CheckboxKeybindData entry;
            if (value.contains("label") && value["label"].is_string())
                entry.label = value["label"].get<std::string>();
            if (value.contains("key"))
                entry.key = value["key"].get<int>();
            if (value.contains("mode"))
                entry.mode = value["mode"].get<int>();
            if (value.contains("enabled"))
                entry.enabled = value["enabled"].get<bool>();
            if (value.contains("active"))
                entry.active = value["active"].get<bool>();
            data_[key] = std::move(entry);
        }
        catch (...) {
            // Skip malformed entries
        }
    }
}

void CheckboxKeybindRegistry::Save(nlohmann::json& config) const {
    json binds = json::object();
    for (const auto& [key, data] : data_) {
        // Only save entries that actually have a key or are set to Always mode
        if (data.key == 0 && data.mode != 2)
            continue;

        json entry;
        entry["label"] = data.label;
        entry["key"] = data.key;
        entry["mode"] = data.mode;
        entry["enabled"] = data.enabled;
        entry["active"] = data.active;
        binds[key] = std::move(entry);
    }
    config["checkboxKeybinds"] = std::move(binds);
}
