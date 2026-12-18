#pragma once
#include <string>
#include <vector>
#include <filesystem>

namespace fs = std::filesystem;

class ConfigManager {
public:
    // Singleton
    static ConfigManager& Get() {
        static ConfigManager instance;
        return instance;
    }

    // Config operations
    void LoadConfig(const std::string& filePath);
    void SaveConfig(const std::string& filePath);
    void DeleteConfig(const std::string& configName);
    void RefreshConfigList();

    // Path operations
    std::string GetConfigPath() const;
    std::string GetConfigDirectory() const;

    // Config list access
    const std::vector<std::string>& GetConfigFiles() const { return configFiles; }

private:
    ConfigManager() = default;
    std::vector<std::string> configFiles;
};

// Macro para acceso rápido
#define g_ConfigManager ConfigManager::Get()