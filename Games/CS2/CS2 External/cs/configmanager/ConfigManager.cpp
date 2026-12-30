#include "ConfigManager.h"
#include "../settings/Settings.h"
#include "../settings/CheckboxKeybinds.h"
#include "../json.hpp"
#include "../cloudconfig/CloudConfig.h"
#include "../../gui_v2/app_context.h"
#include "../../gui_v2/spotify/SpotifyOverlay.h"
#include <fstream>
#include <Windows.h>
#include <algorithm>
#include <thread>
#include <cstring>

using json = nlohmann::json;

static RGBs ReadColor3(const json& cfg, const char* key, const RGBs& def) {
    if (cfg.contains(key) && cfg[key].is_array() && cfg[key].size() >= 3) {
        try {
            return RGBs(cfg[key][0].get<float>(), cfg[key][1].get<float>(), cfg[key][2].get<float>());
        }
        catch (...) { return def; }
    }
    return def;
}

static ImVec4 ReadColor4(const json& cfg, const char* key, const ImVec4& def) {
    if (cfg.contains(key) && cfg[key].is_array() && cfg[key].size() >= 4) {
        try {
            return ImVec4(cfg[key][0].get<float>(), cfg[key][1].get<float>(),
                cfg[key][2].get<float>(), cfg[key][3].get<float>());
        }
        catch (...) { return def; }
    }
    return def;
}

std::string ConfigManager::GetConfigDirectory() const {
    char* appdataPath = nullptr;
    size_t len = 0;
    _dupenv_s(&appdataPath, &len, "APPDATA");
    if (!appdataPath) return "";
    fs::path configDirPath = fs::path(appdataPath) / "SunSet" / "CS2";
    free(appdataPath);
    std::error_code ec;
    fs::create_directories(configDirPath, ec);
    return configDirPath.string();
}

std::string ConfigManager::GetConfigPath() const {
    return (fs::path(GetConfigDirectory()) / "config.json").string();
}

void ConfigManager::RefreshConfigList() {
    configFiles.clear();
    std::string configDir = GetConfigDirectory();
    if (configDir.empty()) return;
    fs::path dirPath(configDir);
    std::error_code ec;
    if (!fs::exists(dirPath, ec) || !fs::is_directory(dirPath, ec)) return;
    for (const auto& entry : fs::directory_iterator(dirPath, ec)) {
        if (ec) break;
        if (!entry.is_regular_file()) continue;
        std::string ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
        if (ext == ".json")
            configFiles.push_back(entry.path().filename().string());
    }
}

void ConfigManager::DeleteConfig(const std::string& configName) {
    if (configName.empty()) return;
    fs::path fullPath = fs::path(GetConfigDirectory()) / configName;
    std::error_code ec;
    if (fullPath.extension() != ".json")
        fullPath += ".json";
    if (fs::exists(fullPath, ec))
        fs::remove(fullPath, ec);
    RefreshConfigList();
}

void ConfigManager::LoadConfig(const std::string& filePath) {
    std::ifstream file(filePath, std::ios::in);
    if (!file.is_open()) return;
    json config;
    try { file >> config; }
    catch (...) { file.close(); return; }
    file.close();

    // ===== ESP =====
    g_Settings.esp.enabled = config.value("espEnabled", false);
    g_Settings.esp.showPreview = config.value("espShowPreview", true);
    g_Settings.esp.health = config.value("healthEnabled", false);
    g_Settings.esp.nameEsp = config.value("NameEsp", false);
    g_Settings.esp.weaponEsp = config.value("WeaponEsp", false);
    g_Settings.esp.healTextEsp = config.value("HealTextEsp", false);
    g_Settings.esp.skeleton = config.value("skeletonEnabled", false);
    g_Settings.esp.box = config.value("boxEnabled", false);
    g_Settings.esp.droppedWeapon = config.value("droppedWeaponEsp", false);
    g_Settings.esp.useWeaponIcons = config.value("useWeaponIcons", false);
    g_Settings.esp.useDroppedWeaponIcons = config.value("useDrppedWeaponIcons", false);
    g_Settings.esp.outOfFovArrows = config.value("outOfFovArrowsEnabled", false);
    g_Settings.esp.arrowOverlapPrevention = config.value("arrowOverlapPrevention", true);
    g_Settings.esp.c4Carrier = config.value("c4CarrierEnabled", false);
    g_Settings.esp.useC4Icon = config.value("useC4Icon", false);
    g_Settings.esp.money = config.value("moneyEnabled", false);
    g_Settings.esp.helmet = config.value("helmetEnabled", false);
    g_Settings.esp.useHelmetIcon = config.value("useHelmetIcon", false);
    g_Settings.esp.defuseKit = config.value("defuseKitEnabled", false);
    g_Settings.esp.useDefuseKitIcon = config.value("useDefuseKitIcon", false);
    g_Settings.esp.plantedC4 = config.value("plantedC4Enabled", false);
    g_Settings.esp.usePlantedC4Icon = config.value("usePlantedC4Icon", false);
    g_Settings.esp.plantedC4Info = config.value("plantedC4InfoEnabled", false);
    g_Settings.esp.showPlantedC4Site = config.value("showPlantedC4Site", false);
    g_Settings.esp.showPlantedC4Timer = config.value("showPlantedC4Timer", false);
    g_Settings.esp.showPlantedC4DefuseStatus = config.value("showPlantedC4DefuseStatus", false);
    g_Settings.esp.showPlantedC4DefuseTime = config.value("showPlantedC4DefuseTime", false);
    g_Settings.esp.espOutline = config.value("espOutline", false);
    g_Settings.esp.chineseHat = config.value("chineseHat", false);
    g_Settings.esp.healthBarColorByHp = config.value("healthBarColorByHp", false);
    g_Settings.esp.distanceEsp = config.value("distanceEsp", false);
    g_Settings.esp.soundEsp = config.value("soundEsp", false);

    // New ESP features
    g_Settings.esp.enemyFovIndicator = config.value("enemyFovIndicator", false);
    g_Settings.esp.movementPrediction = config.value("movementPrediction", false);
    g_Settings.esp.box3D = config.value("box3D", false);
    g_Settings.esp.visibleCheck = config.value("visibleCheck", false);

    // Auto-Wall ESP
    g_Settings.esp.wallbangEsp = config.value("wallbangEsp", false);
    g_Settings.esp.wallbangDamage = config.value("wallbangDamage", false);
    g_Settings.esp.wallbangIcon = config.value("wallbangIcon", false);
    g_Settings.esp.wallbangSkeleton = config.value("wallbangSkeleton", false);
    g_Settings.esp.penIndicator = config.value("penIndicator", false);
    g_Settings.esp.penIndicatorRadius = config.value("penIndicatorRadius", 16.0f);
    g_Settings.esp.penIndicatorRange = config.value("penIndicatorRange", 2000.0f);
    g_Settings.esp.penIndicatorDamage = config.value("penIndicatorDamage", false);
    g_Settings.esp.penIndicatorIgnoreEnemy = config.value("penIndicatorIgnoreEnemy", false);

    // Player Flags
    g_Settings.esp.playerFlags = config.value("playerFlags", false);
    g_Settings.esp.flagScoped = config.value("flagScoped", true);
    g_Settings.esp.flagFlashed = config.value("flagFlashed", true);
    g_Settings.esp.flagDucking = config.value("flagDucking", true);
    g_Settings.esp.flagReloading = config.value("flagReloading", true);
    g_Settings.esp.flagDefusing = config.value("flagDefusing", true);
    g_Settings.esp.flagPlanting = config.value("flagPlanting", true);
    g_Settings.esp.playerFlagsFontSize = config.value("playerFlagsFontSize", 12.0f);
    g_Settings.esp.colorModePlayerFlags = config.value("colorModePlayerFlags", Static);
    g_Settings.esp.speedPlayerFlags = config.value("speedPlayerFlags", 0.5f);

    // Spectator List
    g_Settings.spectatorList.enabled = config.value("spectatorListEnabled", false);
    g_Settings.spectatorList.showMode = config.value("spectatorListShowMode", false);
    g_Settings.spectatorList.posX = config.value("specListPosX", 20.0f);
    g_Settings.spectatorList.posY = config.value("specListPosY", 200.0f);

    // ESP Colors
    g_Settings.esp.white = ReadColor3(config, "whiteColor", RGBs(1, 1, 1));
    g_Settings.esp.skeletonColor = ReadColor3(config, "skeletonColor", RGBs(1, 1, 1));
    g_Settings.esp.boxColor = ReadColor3(config, "boxColor", RGBs(1, 1, 1));
    g_Settings.esp.droppedWeaponColor = ReadColor3(config, "droppedWeaponColor", RGBs(1, 1, 1));
    g_Settings.esp.arrowColor = ReadColor3(config, "arrowColor", RGBs(1, 1, 1));
    g_Settings.esp.healthColor = ReadColor3(config, "healthColor", RGBs(1, 1, 1));
    g_Settings.esp.nameColor = ReadColor3(config, "NameEspColor", RGBs(1, 1, 1));
    g_Settings.esp.weaponColor = ReadColor3(config, "WeaponEspColor", RGBs(1, 1, 1));
    g_Settings.esp.healTextColor = ReadColor3(config, "HealTextEspColor", RGBs(1, 1, 1));
    g_Settings.esp.c4CarrierColor = ReadColor3(config, "c4CarrierColor", RGBs(1, 1, 1));
    g_Settings.esp.moneyColor = ReadColor3(config, "moneyColor", RGBs(1, 1, 1));
    g_Settings.esp.helmetColor = ReadColor3(config, "helmetColor", RGBs(1, 1, 1));
    g_Settings.esp.defuseKitColor = ReadColor3(config, "defuseKitColor", RGBs(1, 1, 1));
    g_Settings.esp.plantedC4Color = ReadColor3(config, "plantedC4Color", RGBs(1, 1, 1));
    g_Settings.esp.plantedC4InfoColor = ReadColor3(config, "plantedC4InfoColor", RGBs(1, 1, 1));
    g_Settings.esp.chineseHatColor = ReadColor3(config, "chineseHatColor", RGBs(1, 1, 1));
    g_Settings.esp.distanceColor = ReadColor3(config, "distanceColor", RGBs(1, 1, 1));
    g_Settings.esp.soundEspColor = ReadColor3(config, "soundEspColor", RGBs(1, 0.4f, 0));

    // New ESP feature colors
    g_Settings.esp.enemyFovColor = ReadColor3(config, "enemyFovColor", RGBs(1, 0.5f, 0));
    g_Settings.esp.movementPredictionColor = ReadColor3(config, "movementPredictionColor", RGBs(0, 1, 0.5f));
    g_Settings.esp.visibleBoxColor = ReadColor3(config, "visibleBoxColor", RGBs(0, 1, 0));
    g_Settings.esp.wallbangColor = ReadColor3(config, "wallbangColor", RGBs(1.0f, 0.55f, 0.0f));
    g_Settings.esp.penWallbangColor = ReadColor3(config, "penWallbangColor", RGBs(0.2f, 1.0f, 0.5f));
    g_Settings.esp.penBlockedColor = ReadColor3(config, "penBlockedColor", RGBs(1.0f, 0.25f, 0.2f));

    // Player Flags color
    g_Settings.esp.playerFlagsColor = ReadColor3(config, "playerFlagsColor", RGBs(1, 1, 1));

    // Spectator List colors
    g_Settings.spectatorList.textColor = ReadColor3(config, "specListTextColor", RGBs(1, 1, 1));
    g_Settings.spectatorList.bgColor = ReadColor4(config, "specListBgColor", ImVec4(0.05f, 0.05f, 0.1f, 0.75f));

    // ESP Color Modes
    g_Settings.esp.colorModeNameEsp = config.value("colorModeNameEsp", Static);
    g_Settings.esp.colorModeWeaponEsp = config.value("colorModeWeaponEsp", Static);
    g_Settings.esp.colorModeSkeleton = config.value("colorModeSkeleton", Static);
    g_Settings.esp.colorModeBox = config.value("colorModeBox", Static);
    g_Settings.esp.colorModeDroppedWeapon = config.value("colorModeDroppedWeapon", Static);
    g_Settings.esp.colorModeHealth = config.value("colorModeHealth", Static);
    g_Settings.esp.colorModeHealTextEsp = config.value("colorModeHealTextEsp", Static);
    g_Settings.esp.colorModeArrows = config.value("colorModeArrows", Static);
    g_Settings.esp.colorModeC4Carrier = config.value("colorModeC4Carrier", Static);
    g_Settings.esp.colorModeMoney = config.value("colorModeMoney", Static);
    g_Settings.esp.colorModeHelmet = config.value("colorModeHelmet", Static);
    g_Settings.esp.colorModeDefuseKit = config.value("colorModeDefuseKit", Static);
    g_Settings.esp.colorModePlantedC4 = config.value("colorModePlantedC4", Static);
    g_Settings.esp.colorModePlantedC4Info = config.value("colorModePlantedC4Info", Static);
    g_Settings.esp.colorModeChineseHat = config.value("colorModeChineseHat", Static);
    g_Settings.esp.colorModeDistanceEsp = config.value("colorModeDistanceEsp", Static);
    g_Settings.esp.colorModeSoundEsp = config.value("colorModeSoundEsp", Static);

    // New ESP feature color modes
    g_Settings.esp.colorModeEnemyFov = config.value("colorModeEnemyFov", Static);
    g_Settings.esp.colorModeMovementPrediction = config.value("colorModeMovementPrediction", Static);
    g_Settings.esp.colorModeVisibleBox = config.value("colorModeVisibleBox", Static);
    g_Settings.esp.colorModeWallbang = config.value("colorModeWallbang", Static);

    // ESP Speeds
    g_Settings.esp.speed = config.value("speed", 0.5f);
    g_Settings.esp.speedNameEsp = config.value("SpeedNameEsp", 0.5f);
    g_Settings.esp.speedWeaponEsp = config.value("SpeedWeaponEsp", 0.5f);
    g_Settings.esp.speedSkeleton = config.value("SpeedSkeleton", 0.5f);
    g_Settings.esp.speedBox = config.value("SpeedBox", 0.5f);
    g_Settings.esp.speedDroppedWeapon = config.value("SpeedDroppedWeapon", 0.5f);
    g_Settings.esp.speedHealth = config.value("SpeedHealth", 0.5f);
    g_Settings.esp.speedHealTextEsp = config.value("SpeedHealTextEsp", 0.5f);
    g_Settings.esp.speedArrows = config.value("SpeedArrows", 0.5f);
    g_Settings.esp.speedC4Carrier = config.value("SpeedC4Carrier", 0.5f);
    g_Settings.esp.speedMoney = config.value("SpeedMoney", 0.5f);
    g_Settings.esp.speedHelmet = config.value("SpeedHelmet", 0.5f);
    g_Settings.esp.speedDefuseKit = config.value("SpeedDefuseKit", 0.5f);
    g_Settings.esp.speedPlantedC4 = config.value("speedPlantedC4", 0.5f);
    g_Settings.esp.speedPlantedC4Info = config.value("speedPlantedC4Info", 0.5f);
    g_Settings.esp.speedChineseHat = config.value("speedChineseHat", 0.5f);
    g_Settings.esp.speedDistanceEsp = config.value("speedDistanceEsp", 0.5f);
    g_Settings.esp.speedSoundEsp = config.value("speedSoundEsp", 0.5f);

    // New ESP feature speeds
    g_Settings.esp.speedEnemyFov = config.value("speedEnemyFov", 0.5f);
    g_Settings.esp.speedMovementPrediction = config.value("speedMovementPrediction", 0.5f);
    g_Settings.esp.speedVisibleBox = config.value("speedVisibleBox", 0.5f);
    g_Settings.esp.speedWallbang = config.value("speedWallbang", 0.5f);

    // ESP Sizes
    g_Settings.esp.weaponIconSize = config.value("weaponIconSize", 10.0f);
    g_Settings.esp.droppedWeaponIconSize = config.value("droppedWeaponIconSize", 10.0f);
    g_Settings.esp.c4IconSize = config.value("c4IconSize", 15.0f);
    g_Settings.esp.plantedC4IconSize = config.value("plantedC4IconSize", 20.0f);
    g_Settings.esp.skeletonLineThickness = config.value("skeletonLineThickness", 2.0f);
    g_Settings.esp.arrowDistance = config.value("arrowDistance", 100.0f);
    g_Settings.esp.arrowSize = config.value("arrowSize", 15.0f);
    g_Settings.esp.helmetIconSize = config.value("helmetIconSize", 15.0f);
    g_Settings.esp.defuseKitIconSize = config.value("defuseKitIconSize", 15.0f);
    g_Settings.esp.soundEspMaxDist = config.value("soundEspMaxDist", 20.0f);
    g_Settings.esp.soundEspMinSpeed = config.value("soundEspMinSpeed", 60.0f);
    g_Settings.esp.soundEspRadius = config.value("soundEspRadius", 40.0f);
    g_Settings.esp.soundEspSpeed = config.value("soundEspSpeed", 1.0f);
    g_Settings.esp.soundEspDuration = config.value("soundEspDuration", 1.0f);

    // New ESP feature sizes & thickness
    g_Settings.esp.enemyFovLength = config.value("enemyFovLength", 100.0f);
    g_Settings.esp.enemyFovThickness = config.value("enemyFovThickness", 2.0f);
    g_Settings.esp.movementPredictionTime = config.value("movementPredictionTime", 0.5f);
    g_Settings.esp.movementPredictionThickness = config.value("movementPredictionThickness", 2.0f);
    g_Settings.esp.box3DThickness = config.value("box3DThickness", 1.5f);

    // ===== CHAMS =====
    g_Settings.chams.enabled = config.value("chamsEnabled", false);
    g_Settings.chams.wireframe = config.value("chamsWireframe", false);
    g_Settings.chams.wireframeAlpha = config.value("chamsWireframeAlpha", 1.0f);
    g_Settings.chams.visibleColor = ReadColor3(config, "chamsVisibleColor", RGBs(0.0f, 0.86f, 0.31f));
    g_Settings.chams.visibleAlpha = config.value("chamsVisibleAlpha", 1.0f);
    g_Settings.chams.colorModeVisible = config.value("chamsColorModeVisible", Static);
    g_Settings.chams.speedVisible = config.value("chamsSpeedVisible", 0.5f);
    g_Settings.chams.occludedColor = ReadColor3(config, "chamsOccludedColor", RGBs(0.86f, 0.20f, 0.20f));
    g_Settings.chams.occludedAlpha = config.value("chamsOccludedAlpha", 0.6f);
    g_Settings.chams.colorModeOccluded = config.value("chamsColorModeOccluded", Static);
    g_Settings.chams.speedOccluded = config.value("chamsSpeedOccluded", 0.5f);
    g_Settings.chams.smoothTransition = config.value("chamsSmoothTransition", true);
    g_Settings.chams.transitionSpeed = config.value("chamsTransitionSpeed", 10.0f);
    g_Settings.chams.wallbangChams = config.value("chamsWallbangChams", false);
    g_Settings.chams.wallbangColor = ReadColor3(config, "chamsWallbangColor", RGBs(1.0f, 0.6f, 0.0f));
    g_Settings.chams.wallbangAlpha = config.value("chamsWallbangAlpha", 0.6f);

    // ===== AIMBOT =====
    g_Settings.aimbot.enabled = config.value("AimbotEnabled", false);
    g_Settings.aimbot.drawFov = config.value("drawFov", false);
    g_Settings.aimbot.drawFovOnlyWhenActive = config.value("drawFovOnlyWhenActive", false);
    g_Settings.aimbot.fov = config.value("aimbotFov", 30.0f);
    g_Settings.aimbot.fovColor = ReadColor3(config, "fovColor", RGBs(1, 1, 1));
    g_Settings.aimbot.fovColorMode = config.value("fovColorMode", Static);
    g_Settings.aimbot.fovColorSpeed = config.value("fovColorSpeed", 0.5f);
    g_Settings.aimbot.smooth = config.value("AimSmooth", 1.0f);
    g_Settings.aimbot.visibilityCheck = config.value("VisibilityCheck", false);
    g_Settings.aimbot.autoWall = config.value("AutoWall", false);
    g_Settings.aimbot.minWallbangDamage = config.value("MinWallbangDamage", 10.0f);
    g_Settings.aimbot.autoFire = config.value("AutoFireEnabled", false);
    g_Settings.aimbot.prediction = config.value("PredictionEnabled", false);
    g_Settings.aimbot.microJitter = config.value("MicroJitterEnabled", false);
    g_Settings.aimbot.microJitterIntensity = config.value("MicroJitterIntensity", 0.3f);
    g_Settings.aimbot.boneSelector = static_cast<BoneSelection>(config.value("BoneSelector", 0));
    g_Settings.aimbot.hitboxes.head = config.value("HitboxHead", true);
    g_Settings.aimbot.hitboxes.neck = config.value("HitboxNeck", false);
    g_Settings.aimbot.hitboxes.chest = config.value("HitboxChest", true);
    g_Settings.aimbot.hitboxes.stomach = config.value("HitboxStomach", false);
    g_Settings.aimbot.hitboxes.pelvis = config.value("HitboxPelvis", false);
    g_Settings.aimbot.hitboxes.arms = config.value("HitboxArms", false);
    g_Settings.aimbot.hitboxes.legs = config.value("HitboxLegs", false);
    g_Settings.aimbot.key = static_cast<ImGuiKey>(config.value("aimbotkey", (int)ImGuiKey_None));
    g_Settings.aimbot.mode = static_cast<AimbotMode>(config.value("aimbotmode", 0));
    if (config.contains("aimbotWeaponCfgs") && config["aimbotWeaponCfgs"].is_object()) {
        for (auto& [key, val] : config["aimbotWeaponCfgs"].items()) {
            try {
                uint16_t wid = static_cast<uint16_t>(std::stoi(key));
                WeaponAimConfig wcfg;
                if (val.is_object()) {
                    wcfg.enabled = val.value("enabled", true);
                    wcfg.visibilityCheck = val.value("visibilityCheck", false);
                    wcfg.autoFire = val.value("autoFire", false);
                    wcfg.prediction = val.value("prediction", false);
                    wcfg.microJitter = val.value("microJitter", false);
                    wcfg.microJitterIntensity = val.value("microJitterIntensity", 0.3f);
                    wcfg.fov = val.value("fov", 30.0f);
                    wcfg.smooth = val.value("smooth", 1.0f);
                    wcfg.customHitboxes = val.value("customHitboxes", false);
                    wcfg.hitboxes.head = val.value("hitboxHead", true);
                    wcfg.hitboxes.neck = val.value("hitboxNeck", false);
                    wcfg.hitboxes.chest = val.value("hitboxChest", true);
                    wcfg.hitboxes.stomach = val.value("hitboxStomach", false);
                    wcfg.hitboxes.pelvis = val.value("hitboxPelvis", false);
                    wcfg.hitboxes.arms = val.value("hitboxArms", false);
                    wcfg.hitboxes.legs = val.value("hitboxLegs", false);
                }
                g_Settings.aimbot.weaponConfigs[wid] = wcfg;
            }
            catch (...) {}
        }
    }

    // ===== TRIGGERBOT =====
    g_Settings.triggerbot.enabled = config.value("triggerbotEnabled", false);
    g_Settings.triggerbot.autoWall = config.value("triggerbotAutoWall", false);
    g_Settings.triggerbot.minWallbangDamage = config.value("triggerbotMinWallbangDamage", 10.0f);
    g_Settings.triggerbot.customDelay = config.value("delay", false);
    g_Settings.triggerbot.delayBefore = config.value("triggerbotDelay", 2.0f);
    g_Settings.triggerbot.delayAfter = config.value("triggerbotDelayBS", 100.0f);
    g_Settings.triggerbot.mode = static_cast<TriggerbotMode>(config.value("triggerbotMode", 0));
    g_Settings.triggerbot.key = static_cast<ImGuiKey>(config.value("triggerbotKey", (int)ImGuiKey_None));
    if (config.contains("triggerbotWeaponCfgs") && config["triggerbotWeaponCfgs"].is_object()) {
        for (auto& [key, val] : config["triggerbotWeaponCfgs"].items()) {
            try {
                uint16_t wid = static_cast<uint16_t>(std::stoi(key));
                WeaponTriggerConfig wcfg;
                if (val.is_object()) {
                    wcfg.enabled = val.value("enabled", true);
                    wcfg.customDelay = val.value("customDelay", false);
                    wcfg.delayBefore = val.value("delayBefore", 2.0f);
                    wcfg.delayAfter = val.value("delayAfter", 100.0f);
                    wcfg.rcsEnabled = val.value("rcsEnabled", false);
                    wcfg.rcsStrength = val.value("rcsStrength", 30.0f);
                }
                g_Settings.triggerbot.weaponConfigs[wid] = wcfg;
            }
            catch (...) {}
        }
    }

    // ===== RCS =====
    g_Settings.rcs.enabled = config.value("rcsEnabled", false);
    g_Settings.rcs.strength = config.value("rcsStrength", 100.0f);
    g_Settings.rcs.startBullet = config.value("rcsStartBullet", 1);
    g_Settings.rcs.yawScale = config.value("rcsYawScale", 1.0f);
    g_Settings.rcs.pitchScale = config.value("rcsPitchScale", 1.0f);

    // ===== SEMI-RAGE =====
    g_Settings.semiRage.enabled = config.value("semiRageEnabled", false);
    g_Settings.semiRage.autoStop = config.value("semiRageAutoStop", false);
    g_Settings.semiRage.autoWall = config.value("semiRageAutoWall", false);
    g_Settings.semiRage.minWallbangDamage = config.value("semiRageMinWallbangDamage", 10.0f);
    g_Settings.semiRage.autoPeek = config.value("semiRageAutoPeek", false);
    g_Settings.semiRage.autoSensitivity = config.value("semiRageAutoSensitivity", true);
    g_Settings.semiRage.sensitivity = config.value("semiRageSensitivity", 1.0f);
    g_Settings.semiRage.maxAimAnglePerTick = config.value("semiRageMaxAimAnglePerTick", 8.0f);
    g_Settings.semiRage.key = static_cast<ImGuiKey>(config.value("semiRageKey", (int)ImGuiKey_None));
    g_Settings.semiRage.peekKey = static_cast<ImGuiKey>(config.value("semiRagePeekKey", (int)ImGuiKey_None));
    g_Settings.semiRage.mode = static_cast<SemiRageMode>(config.value("semiRageMode", 0));
    g_Settings.semiRage.peekMode = static_cast<AutoPeekMode>(config.value("semiRagePeekMode", 0));

    // ===== MISC =====
    g_Settings.misc.watermark = config.value("watermarkEnabled", false);
    g_Settings.misc.watermarkShowFPS = config.value("watermarkShowFPS", true);
    g_Settings.misc.watermarkShowPing = config.value("watermarkShowPing", true);
    g_Settings.misc.watermarkShowTime = config.value("watermarkShowTime", true);
    g_Settings.misc.watermarkShowUsername = config.value("watermarkShowUsername", true);
    g_Settings.misc.keybindIndicator = config.value("keybindIndicator", false);
    g_Settings.keybindPos.x = config.value("keybindPosX", 0.0f);
    g_Settings.keybindPos.y = config.value("keybindPosY", 0.0f);
    g_Settings.watermarkPos.x = config.value("watermarkPosX", 0.0f);
    g_Settings.watermarkPos.y = config.value("watermarkPosY", 0.0f);
    g_Settings.misc.noFlash = config.value("NoFlash", false);
    g_Settings.misc.noSmoke = config.value("noSmokeEnabled", false);
    g_Settings.misc.jumpThrow = config.value("JumpThrow", false);
    g_Settings.misc.jumpThrowKey = static_cast<ImGuiKey>(config.value("JumpKey", (int)ImGuiKey_None));
    g_Settings.misc.movementJumpKey.type = static_cast<JumpKeyType>(config.value("movementJumpKeyType", static_cast<int>(JumpKeyType::Keyboard)));
    g_Settings.misc.movementJumpKey.vkCode = config.value("movementJumpKeyVk", static_cast<int>(VK_SPACE));
    g_Settings.misc.fakeAngles = config.value("fakeAngles", false);
    g_Settings.misc.autoAccept = config.value("AutoAccept", false);
    g_Settings.misc.watermarkTransparency = config.value("watermarkTransparency", 0.9f);
    g_Settings.misc.targetFPS = config.value("targetFPS", 144.0f);

    // ===== SPOTIFY OVERLAY =====
    SpotifyOverlay::g_enabled = config.value("spotifyEnabled", true);
    SpotifyOverlay::g_showInMenu = config.value("spotifyShowInMenu", true);
    SpotifyOverlay::g_showOnlyWhenPlaying = config.value("spotifyShowOnlyWhenPlaying", false);
    SpotifyOverlay::g_showAlbumArt = config.value("spotifyShowAlbumArt", true);
    SpotifyOverlay::g_protrudingArt = config.value("spotifyProtrudingArt", true);
    SpotifyOverlay::g_showLyrics = config.value("spotifyShowLyrics", true);
    SpotifyOverlay::g_karaokeEffect = config.value("spotifyKaraokeEffect", true);
    SpotifyOverlay::g_smoothScroll = config.value("spotifySmoothScroll", true);
    SpotifyOverlay::g_showControls = config.value("spotifyShowControls", true);
    SpotifyOverlay::g_scale = config.value("spotifyScale", 1.0f);
    SpotifyOverlay::g_lyricOffsetMs = config.value("spotifyLyricOffsetMs", 0.0f);
    SpotifyOverlay::g_position.x = config.value("spotifyPosX", -1.0f);
    SpotifyOverlay::g_position.y = config.value("spotifyPosY", -1.0f);

    // ===== GRENADE PREDICTION =====
    g_Settings.grenadePred.enabled = config.value("grenadePredEnabled", false);
    g_Settings.grenadePred.mode = config.value("grenadePredMode", 0);
    g_Settings.grenadePred.key = static_cast<ImGuiKey>(config.value("grenadePredKey", (int)ImGuiKey_None));

    // ===== BACKTRACK =====
    g_Settings.backtrack.drawSkeleton = config.value("backtrackDrawSkeleton", false);
    g_Settings.backtrack.skeletonColor = ReadColor3(config, "backtrackSkeletonColor", RGBs(0.5f, 0.8f, 1.0f));
    g_Settings.backtrack.skeletonThickness = config.value("backtrackSkeletonThickness", 2.0f);
    g_Settings.backtrack.colorMode = config.value("backtrackColorMode", Static);
    g_Settings.backtrack.colorSpeed = config.value("backtrackColorSpeed", 0.5f);

    // ===== CROSSHAIR =====
    g_Settings.crosshair.enabled = config.value("crosshairEnabled", false);
    g_Settings.crosshair.forceSniperCrosshair = config.value("forceSniperCrosshair", false);
    g_Settings.crosshair.length = config.value("crosshairLength", 5.0f);
    g_Settings.crosshair.thickness = config.value("crosshairThickness", 1.0f);
    g_Settings.crosshair.crosshairColorMode = config.value("crosshairColorMode", Static);
    g_Settings.crosshair.crosshairColorSpeed = config.value("crosshairColorSpeed", 0.5f);
    g_Settings.crosshair.crosshairColor = ReadColor3(config, "crosshairColor", RGBs(1, 1, 1));

    // ===== RADAR =====
    g_Settings.radar.enabled = config.value("radarEnabled", false);
    g_Settings.radar.showTeammates = config.value("radarShowTeammates", false);
    g_Settings.radar.showEnemies = config.value("radarShowEnemies", true);

    // ===== HIT MARKERS =====
    g_Settings.hitMarkers.enabled = config.value("hmEnabled", false);
    g_Settings.hitMarkers.sound = config.value("hmSound", false);
    g_Settings.hitMarkers.damageNumbers = config.value("hmDamageNumbers", false);
    g_Settings.hitMarkers.worldHitMarker = config.value("hmWorld", false);
    g_Settings.hitMarkers.duration = config.value("hmDuration", 0.6f);
    g_Settings.hitMarkers.size = config.value("hmSize", 12.0f);
    g_Settings.hitMarkers.thickness = config.value("hmThickness", 2.0f);
    g_Settings.hitMarkers.gap = config.value("hmGap", 4.0f);
    g_Settings.hitMarkers.numberSize = config.value("hmNumberSize", 16.0f);
    g_Settings.hitMarkers.numberRiseSpeed = config.value("hmNumberRise", 50.0f);
    g_Settings.hitMarkers.numberDuration = config.value("hmNumberDuration", 1.4f);
    g_Settings.hitMarkers.color = ReadColor3(config, "hmColor", RGBs{ 1,1,1 });
    g_Settings.hitMarkers.killColor = ReadColor3(config, "hmKillColor", RGBs{ 1.0f,0.35f,0.35f });
    g_Settings.hitMarkers.damageNumberColor = ReadColor3(config, "hmDamageColor", RGBs{ 1.0f,0.85f,0.20f });
    g_Settings.hitMarkers.headshotColor = ReadColor3(config, "hmHeadshotColor", RGBs{ 1.0f,0.30f,0.30f });

    // ===== BHOP =====
    g_Settings.bhop.enabled = config.value("bhopEnabled", false);
    g_Settings.bhop.delayMs = config.value("bhopDelayMs", 8);
    g_Settings.bhop.key = static_cast<ImGuiKey>(config.value("bhopKey", (int)ImGuiKey_None));

    // ===== VIEW MODEL =====
    g_Settings.viewModel.enabled = config.value("vmEnabled", false);
    g_Settings.viewModel.fov = config.value("vmFov", 90);

    // ===== EDGE JUMP =====
    g_Settings.edgeJump.enabled = config.value("edgeJumpEnabled", false);
    g_Settings.edgeJump.key = static_cast<ImGuiKey>(config.value("edgeJumpKey", (int)ImGuiKey_None));
    g_Settings.edgeJump.mode = config.value("edgeJumpMode", 2);
    g_Settings.edgeJump.duckInAir = config.value("edgeJumpDuckInAir", true);
    g_Settings.edgeJump.duckKey.type = static_cast<JumpKeyType>(config.value("edgeJumpDuckKeyType", static_cast<int>(JumpKeyType::Keyboard)));
    g_Settings.edgeJump.duckKey.vkCode = config.value("edgeJumpDuckKeyVk", static_cast<int>(VK_CONTROL));

    // ===== SMART WEAPONS =====
    g_Settings.smartWeapons.quickSwitch.enabled = config.value("quickSwitchEnabled", false);
    g_Settings.smartWeapons.quickSwitch.key = static_cast<ImGuiKey>(config.value("quickSwitchKey", (int)ImGuiKey_None));
    g_Settings.smartWeapons.fastReload.enabled = config.value("fastReloadEnabled", false);
    g_Settings.smartWeapons.fastReload.key = static_cast<ImGuiKey>(config.value("fastReloadKey", (int)ImGuiKey_None));
    g_Settings.smartWeapons.knifeKey = config.value("smartWeaponsKnifeKey", static_cast<int>(0x33));
    g_Settings.smartWeapons.primaryKey = config.value("smartWeaponsPrimaryKey", static_cast<int>(0x31));
    g_Settings.smartWeapons.secondaryKey = config.value("smartWeaponsSecondaryKey", static_cast<int>(0x32));

    // ===== AUTO KNIFE =====
    g_Settings.autoKnife.enabled = config.value("autoKnifeEnabled", false);
    g_Settings.autoKnife.key = static_cast<ImGuiKey>(config.value("autoKnifeKey", (int)ImGuiKey_None));
    g_Settings.autoKnife.mode = static_cast<TriggerbotMode>(config.value("autoKnifeMode", (int)TriggerbotMode::Always));
    g_Settings.autoKnife.distance = config.value("autoKnifeDistance", 70.0f);
    g_Settings.autoKnife.smartMode = config.value("autoKnifeSmartMode", true);
    g_Settings.autoKnife.teamCheck = config.value("autoKnifeTeamCheck", true);

    // ===== AUTO ZEUS =====
    g_Settings.autoZeus.enabled = config.value("autoZeusEnabled", false);
    g_Settings.autoZeus.key = static_cast<ImGuiKey>(config.value("autoZeusKey", (int)ImGuiKey_None));
    g_Settings.autoZeus.mode = static_cast<TriggerbotMode>(config.value("autoZeusMode", (int)TriggerbotMode::Always));
    g_Settings.autoZeus.distance = config.value("autoZeusDistance", 150.0f);
    g_Settings.autoZeus.teamCheck = config.value("autoZeusTeamCheck", true);

    // ===== ANTI-AFK =====
    g_Settings.antiAfk.enabled = config.value("antiAfkEnabled", false);
    g_Settings.antiAfk.intervalSeconds = config.value("antiAfkIntervalSeconds", 5);
    g_Settings.antiAfk.inGameOnly = config.value("antiAfkInGameOnly", true);

    // ===== SMOKE TIMER =====
    g_Settings.smokeTimer.enabled = config.value("smokeTimerEnabled", false);
    g_Settings.smokeTimer.showTimer = config.value("smokeShowTimer", true);
    g_Settings.smokeTimer.showSmoke = config.value("smokeShowSmoke", true);
    g_Settings.smokeTimer.showFire = config.value("smokeShowFire", true);
    g_Settings.smokeTimer.showHe = config.value("smokeShowHe", true);
    g_Settings.smokeTimer.showFlash = config.value("smokeShowFlash", true);
    g_Settings.smokeTimer.showDecoy = config.value("smokeShowDecoy", true);
    g_Settings.smokeTimer.smokeColor = ReadColor3(config, "smokeColor", RGBs(0.5f, 0.8f, 1.0f));
    g_Settings.smokeTimer.fireColor = ReadColor3(config, "fireColor", RGBs(1.0f, 0.5f, 0.0f));
    g_Settings.smokeTimer.heColor = ReadColor3(config, "heColor", RGBs(1.0f, 1.0f, 0.2f));
    g_Settings.smokeTimer.flashColor = ReadColor3(config, "flashColor", RGBs(0.2f, 1.0f, 0.8f));
    g_Settings.smokeTimer.decoyColor = ReadColor3(config, "decoyColor", RGBs(1.0f, 0.4f, 0.8f));
    g_Settings.smokeTimer.showIcon = config.value("smokeShowIcon", true);
    g_Settings.smokeTimer.showBackground = config.value("smokeShowBackground", true);
    g_Settings.smokeTimer.showProgressBar = config.value("smokeShowBar", true);
    g_Settings.smokeTimer.showDistance = config.value("smokeShowDistance", true);
    g_Settings.smokeTimer.showWorldCircle = config.value("smokeShowCircle", true);
    g_Settings.smokeTimer.showWarning = config.value("smokeShowWarning", true);
    g_Settings.smokeTimer.showTrajectory = config.value("smokeShowTrajectory", true);
    g_Settings.smokeTimer.scale = config.value("smokeScale", 1.0f);

    // ===== HIT SOUND =====
    g_Settings.hitSound.hitSoundEnabled = config.value("hitSoundEnabled", false);
    g_Settings.hitSound.killSoundEnabled = config.value("killSoundEnabled", false);
    g_Settings.hitSound.hitSoundIndex = config.value("hitSoundIndex", 0);
    g_Settings.hitSound.killSoundIndex = config.value("killSoundIndex", 0);
    g_Settings.hitSound.volume = config.value("hitSoundVolume", 0.5f);

    // ===== STREAM PROOF =====
    g_Settings.streamProof.enabled = config.value("streamProofEnabled", true);

    // ===== DISCORD RPC =====
    g_Settings.discord.enabled = config.value("discordEnabled", false);
    g_Settings.discord.showElapsed = config.value("discordShowElapsed", true);
    g_Settings.discord.showState = config.value("discordShowState", true);
    {
        auto copyStr = [&](const char* key, char* dst, size_t cap, const char* def) {
            std::string v = config.value(key, std::string(def));
            strncpy_s(dst, cap, v.c_str(), _TRUNCATE);
            };
        copyStr("discordClientId", g_Settings.discord.clientId, sizeof(g_Settings.discord.clientId), g_Settings.discord.clientId);
        copyStr("discordDetails", g_Settings.discord.details, sizeof(g_Settings.discord.details), g_Settings.discord.details);
        copyStr("discordState", g_Settings.discord.state, sizeof(g_Settings.discord.state), g_Settings.discord.state);
        copyStr("discordLargeImg", g_Settings.discord.largeImage, sizeof(g_Settings.discord.largeImage), g_Settings.discord.largeImage);
        copyStr("discordLargeTxt", g_Settings.discord.largeText, sizeof(g_Settings.discord.largeText), g_Settings.discord.largeText);
        copyStr("discordSmallImg", g_Settings.discord.smallImage, sizeof(g_Settings.discord.smallImage), g_Settings.discord.smallImage);
        copyStr("discordSmallTxt", g_Settings.discord.smallText, sizeof(g_Settings.discord.smallText), g_Settings.discord.smallText);
    }

    // ===== GUI SETTINGS =====
    g_title_effect = config.value("titleEffect", g_title_effect);
    g_title_effect_color = ReadColor4(config, "titleEffectColor", g_title_effect_color);
    g_title_glow_intensity = config.value("titleGlowIntensity", g_title_glow_intensity);
    g_disable_animations = config.value("disableAnimations", g_disable_animations);
    g_sound_effects = config.value("soundEffects", g_sound_effects);
    g_fatality_mouse_effect = config.value("fatalityMouseEffect", g_fatality_mouse_effect);
    if (config.contains("menuEffects") && config["menuEffects"].is_array() && config["menuEffects"].size() >= 2) {
        g_menu_effects[0] = config["menuEffects"][0].get<bool>();
        g_menu_effects[1] = config["menuEffects"][1].get<bool>();
    }

    g_menu_accent = ReadColor4(config, "menuAccentColor", g_menu_accent);
    g_menu_background_color = ReadColor4(config, "menuBackgroundColor", g_menu_background_color);
    g_sidebar_background_color = ReadColor4(config, "sidebarBackgroundColor", g_sidebar_background_color);
    g_child_background_color = ReadColor4(config, "childBackgroundColor", g_child_background_color);
    g_control_background_color = ReadColor4(config, "controlBackgroundColor", g_control_background_color);
    g_popup_background_color = ReadColor4(config, "popupBackgroundColor", g_popup_background_color);
    g_line_color = ReadColor4(config, "lineColor", g_line_color);
    g_icon_color = ReadColor4(config, "iconColor", g_icon_color);
    g_inactive_color = ReadColor4(config, "inactiveColor", g_inactive_color);
    g_normal_color = ReadColor4(config, "normalColor", g_normal_color);
    g_checkbox_background_color = ReadColor4(config, "checkboxBackgroundColor", g_checkbox_background_color);
    g_checkbox_active_color = ReadColor4(config, "checkboxActiveColor", g_checkbox_active_color);
    g_checkbox_knob_color = ReadColor4(config, "checkboxKnobColor", g_checkbox_knob_color);
    g_checkbox_disabled_particle_color = ReadColor4(config, "checkboxDisabledParticleColor", g_checkbox_disabled_particle_color);
    g_slider_background_color = ReadColor4(config, "sliderBackgroundColor", g_slider_background_color);
    g_slider_active_color = ReadColor4(config, "sliderActiveColor", g_slider_active_color);
    g_slider_knob_color = ReadColor4(config, "sliderKnobColor", g_slider_knob_color);
    g_particle_color = ReadColor4(config, "particleColor", g_particle_color);

    // ===== WATERMARK THEME =====
    g_Settings.watermarkTheme.background = ReadColor4(config, "wtBackground", ImVec4(17 / 255.f, 20 / 255.f, 24 / 255.f, 0.85f));
    g_Settings.watermarkTheme.accent = ReadColor4(config, "wtAccent", ImVec4(38 / 255.f, 115 / 255.f, 242 / 255.f, 1.0f));
    g_Settings.watermarkTheme.brand = ReadColor4(config, "wtBrand", ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    g_Settings.watermarkTheme.label = ReadColor4(config, "wtLabel", ImVec4(0.55f, 0.58f, 0.62f, 1.0f));
    g_Settings.watermarkTheme.value = ReadColor4(config, "wtValue", ImVec4(0.27f, 0.85f, 0.37f, 1.0f));
    g_Settings.watermarkTheme.dot = ReadColor4(config, "wtDot", ImVec4(0.27f, 0.85f, 0.37f, 1.0f));
    g_Settings.watermarkTheme.border = ReadColor4(config, "wtBorder", ImVec4(0.25f, 0.27f, 0.30f, 0.25f));

    // ===== KEYBIND THEME =====
    g_Settings.keybindTheme.background = ReadColor4(config, "ktBackground", ImVec4(17 / 255.f, 20 / 255.f, 24 / 255.f, 0.90f));
    g_Settings.keybindTheme.accent = ReadColor4(config, "ktAccent", ImVec4(45 / 255.f, 125 / 255.f, 255 / 255.f, 1.0f));
    g_Settings.keybindTheme.glow = ReadColor4(config, "ktGlow", ImVec4(45 / 255.f, 125 / 255.f, 255 / 255.f, 0.35f));
    g_Settings.keybindTheme.textPrimary = ReadColor4(config, "ktTextPrimary", ImVec4(242 / 255.f, 244 / 255.f, 246 / 255.f, 1.0f));
    g_Settings.keybindTheme.textSecondary = ReadColor4(config, "ktTextSecondary", ImVec4(138 / 255.f, 144 / 255.f, 153 / 255.f, 1.0f));
    g_Settings.keybindTheme.border = ReadColor4(config, "ktBorder", ImVec4(1.0f, 1.0f, 1.0f, 0.05f));

    // ===== GUI COLORS =====
    Theme::Background = ReadColor4(config, "bgColor", ImVec4(10 / 255.f, 15 / 255.f, 23 / 255.f, 240 / 255.f));
    g_Settings.colors.tabInactive = ReadColor4(config, "tabInactiveColor", ImVec4(26 / 255.f, 89 / 255.f, 191 / 255.f, 64 / 255.f));
    g_Settings.colors.tabHovered = ReadColor4(config, "tabHoveredColor", ImVec4(38 / 255.f, 115 / 255.f, 242 / 255.f, 115 / 255.f));
    g_Settings.colors.tabActive = ReadColor4(config, "tabActiveColor", ImVec4(26 / 255.f, 102 / 255.f, 230 / 255.f, 153 / 255.f));
    g_Settings.colors.checkboxActive = ReadColor4(config, "checkboxActive", ImVec4(38 / 255.f, 115 / 255.f, 242 / 255.f, 255 / 255.f));
    g_Settings.colors.frameBackground = ReadColor4(config, "Framebc", ImVec4(18 / 255.f, 64 / 255.f, 153 / 255.f, 191 / 255.f));
    g_Settings.colors.frameHover = ReadColor4(config, "FrameHover", ImVec4(26 / 255.f, 102 / 255.f, 230 / 255.f, 230 / 255.f));
    g_Settings.colors.button = ReadColor4(config, "buttonColor", ImVec4(15 / 255.f, 77 / 255.f, 179 / 255.f, 255 / 255.f));
    g_Settings.colors.watermarkText = ReadColor4(config, "watermarkTextColor", ImVec4(38 / 255.f, 115 / 255.f, 242 / 255.f, 1.0f));
    g_Settings.colors.watermarkBackground = ReadColor4(config, "watermarkBackGroundColor", ImVec4(10 / 255.f, 15 / 255.f, 23 / 255.f, 0.85f));

    // ===== GLOBAL CHECKBOX KEYBINDS =====
    g_CheckboxKeybindRegistry.Load(config);
    g_CheckboxKeybindRegistry.BindAllFeatures();
    g_CheckboxKeybindRegistry.MigrateLegacyEntries();
}

void ConfigManager::SaveConfig(const std::string& filePath) {
    std::error_code ec;
    fs::path parent = fs::path(filePath).parent_path();
    if (!parent.empty()) fs::create_directories(parent, ec);

    std::ofstream outFile(filePath, std::ios::out | std::ios::trunc);
    if (!outFile.is_open()) return;

    json config;

    // ===== ESP =====
    config["espEnabled"] = g_Settings.esp.enabled;
    config["espShowPreview"] = g_Settings.esp.showPreview;
    config["healthEnabled"] = g_Settings.esp.health;
    config["NameEsp"] = g_Settings.esp.nameEsp;
    config["WeaponEsp"] = g_Settings.esp.weaponEsp;
    config["HealTextEsp"] = g_Settings.esp.healTextEsp;
    config["skeletonEnabled"] = g_Settings.esp.skeleton;
    config["boxEnabled"] = g_Settings.esp.box;
    config["droppedWeaponEsp"] = g_Settings.esp.droppedWeapon;
    config["useWeaponIcons"] = g_Settings.esp.useWeaponIcons;
    config["useDrppedWeaponIcons"] = g_Settings.esp.useDroppedWeaponIcons;
    config["outOfFovArrowsEnabled"] = g_Settings.esp.outOfFovArrows;
    config["arrowOverlapPrevention"] = g_Settings.esp.arrowOverlapPrevention;
    config["c4CarrierEnabled"] = g_Settings.esp.c4Carrier;
    config["useC4Icon"] = g_Settings.esp.useC4Icon;
    config["moneyEnabled"] = g_Settings.esp.money;
    config["helmetEnabled"] = g_Settings.esp.helmet;
    config["useHelmetIcon"] = g_Settings.esp.useHelmetIcon;
    config["defuseKitEnabled"] = g_Settings.esp.defuseKit;
    config["useDefuseKitIcon"] = g_Settings.esp.useDefuseKitIcon;
    config["plantedC4Enabled"] = g_Settings.esp.plantedC4;
    config["plantedC4InfoEnabled"] = g_Settings.esp.plantedC4Info;
    config["usePlantedC4Icon"] = g_Settings.esp.usePlantedC4Icon;
    config["showPlantedC4Site"] = g_Settings.esp.showPlantedC4Site;
    config["showPlantedC4Timer"] = g_Settings.esp.showPlantedC4Timer;
    config["showPlantedC4DefuseStatus"] = g_Settings.esp.showPlantedC4DefuseStatus;
    config["showPlantedC4DefuseTime"] = g_Settings.esp.showPlantedC4DefuseTime;
    config["espOutline"] = g_Settings.esp.espOutline;
    config["chineseHat"] = g_Settings.esp.chineseHat;
    config["healthBarColorByHp"] = g_Settings.esp.healthBarColorByHp;
    config["distanceEsp"] = g_Settings.esp.distanceEsp;
    config["soundEsp"] = g_Settings.esp.soundEsp;

    // New ESP features
    config["enemyFovIndicator"] = g_Settings.esp.enemyFovIndicator;
    config["movementPrediction"] = g_Settings.esp.movementPrediction;
    config["box3D"] = g_Settings.esp.box3D;
    config["visibleCheck"] = g_Settings.esp.visibleCheck;

    // Auto-Wall ESP
    config["wallbangEsp"] = g_Settings.esp.wallbangEsp;
    config["wallbangDamage"] = g_Settings.esp.wallbangDamage;
    config["wallbangIcon"] = g_Settings.esp.wallbangIcon;
    config["wallbangSkeleton"] = g_Settings.esp.wallbangSkeleton;
    config["penIndicator"] = g_Settings.esp.penIndicator;
    config["penIndicatorRadius"] = g_Settings.esp.penIndicatorRadius;
    config["penIndicatorRange"] = g_Settings.esp.penIndicatorRange;
    config["penIndicatorDamage"] = g_Settings.esp.penIndicatorDamage;
    config["penIndicatorIgnoreEnemy"] = g_Settings.esp.penIndicatorIgnoreEnemy;

    // Player Flags
    config["playerFlags"] = g_Settings.esp.playerFlags;
    config["flagScoped"] = g_Settings.esp.flagScoped;
    config["flagFlashed"] = g_Settings.esp.flagFlashed;
    config["flagDucking"] = g_Settings.esp.flagDucking;
    config["flagReloading"] = g_Settings.esp.flagReloading;
    config["flagDefusing"] = g_Settings.esp.flagDefusing;
    config["flagPlanting"] = g_Settings.esp.flagPlanting;
    config["playerFlagsFontSize"] = g_Settings.esp.playerFlagsFontSize;
    config["colorModePlayerFlags"] = g_Settings.esp.colorModePlayerFlags;
    config["speedPlayerFlags"] = g_Settings.esp.speedPlayerFlags;
    config["playerFlagsColor"] = { g_Settings.esp.playerFlagsColor.r, g_Settings.esp.playerFlagsColor.g, g_Settings.esp.playerFlagsColor.b };

    // Spectator List
    config["spectatorListEnabled"] = g_Settings.spectatorList.enabled;
    config["spectatorListShowMode"] = g_Settings.spectatorList.showMode;
    config["specListPosX"] = g_Settings.spectatorList.posX;
    config["specListPosY"] = g_Settings.spectatorList.posY;
    config["specListTextColor"] = { g_Settings.spectatorList.textColor.r, g_Settings.spectatorList.textColor.g, g_Settings.spectatorList.textColor.b };
    config["specListBgColor"] = { g_Settings.spectatorList.bgColor.x, g_Settings.spectatorList.bgColor.y, g_Settings.spectatorList.bgColor.z, g_Settings.spectatorList.bgColor.w };

    // ESP Colors
    config["whiteColor"] = { g_Settings.esp.white.r, g_Settings.esp.white.g, g_Settings.esp.white.b };
    config["skeletonColor"] = { g_Settings.esp.skeletonColor.r,      g_Settings.esp.skeletonColor.g,      g_Settings.esp.skeletonColor.b };
    config["boxColor"] = { g_Settings.esp.boxColor.r,           g_Settings.esp.boxColor.g,           g_Settings.esp.boxColor.b };
    config["healthColor"] = { g_Settings.esp.healthColor.r,        g_Settings.esp.healthColor.g,        g_Settings.esp.healthColor.b };
    config["NameEspColor"] = { g_Settings.esp.nameColor.r,          g_Settings.esp.nameColor.g,          g_Settings.esp.nameColor.b };
    config["WeaponEspColor"] = { g_Settings.esp.weaponColor.r,        g_Settings.esp.weaponColor.g,        g_Settings.esp.weaponColor.b };
    config["HealTextEspColor"] = { g_Settings.esp.healTextColor.r,      g_Settings.esp.healTextColor.g,      g_Settings.esp.healTextColor.b };
    config["droppedWeaponColor"] = { g_Settings.esp.droppedWeaponColor.r, g_Settings.esp.droppedWeaponColor.g, g_Settings.esp.droppedWeaponColor.b };
    config["arrowColor"] = { g_Settings.esp.arrowColor.r,         g_Settings.esp.arrowColor.g,         g_Settings.esp.arrowColor.b };
    config["c4CarrierColor"] = { g_Settings.esp.c4CarrierColor.r,     g_Settings.esp.c4CarrierColor.g,     g_Settings.esp.c4CarrierColor.b };
    config["moneyColor"] = { g_Settings.esp.moneyColor.r,         g_Settings.esp.moneyColor.g,         g_Settings.esp.moneyColor.b };
    config["helmetColor"] = { g_Settings.esp.helmetColor.r,        g_Settings.esp.helmetColor.g,        g_Settings.esp.helmetColor.b };
    config["defuseKitColor"] = { g_Settings.esp.defuseKitColor.r,     g_Settings.esp.defuseKitColor.g,     g_Settings.esp.defuseKitColor.b };
    config["plantedC4Color"] = { g_Settings.esp.plantedC4Color.r,     g_Settings.esp.plantedC4Color.g,     g_Settings.esp.plantedC4Color.b };
    config["plantedC4InfoColor"] = { g_Settings.esp.plantedC4InfoColor.r, g_Settings.esp.plantedC4InfoColor.g, g_Settings.esp.plantedC4InfoColor.b };
    config["chineseHatColor"] = { g_Settings.esp.chineseHatColor.r,    g_Settings.esp.chineseHatColor.g,    g_Settings.esp.chineseHatColor.b };
    config["distanceColor"] = { g_Settings.esp.distanceColor.r,      g_Settings.esp.distanceColor.g,      g_Settings.esp.distanceColor.b };
    config["soundEspColor"] = { g_Settings.esp.soundEspColor.r,      g_Settings.esp.soundEspColor.g,      g_Settings.esp.soundEspColor.b };

    // New ESP feature colors
    config["enemyFovColor"] = { g_Settings.esp.enemyFovColor.r, g_Settings.esp.enemyFovColor.g, g_Settings.esp.enemyFovColor.b };
    config["movementPredictionColor"] = { g_Settings.esp.movementPredictionColor.r, g_Settings.esp.movementPredictionColor.g, g_Settings.esp.movementPredictionColor.b };
    config["visibleBoxColor"] = { g_Settings.esp.visibleBoxColor.r, g_Settings.esp.visibleBoxColor.g, g_Settings.esp.visibleBoxColor.b };
    config["wallbangColor"] = { g_Settings.esp.wallbangColor.r, g_Settings.esp.wallbangColor.g, g_Settings.esp.wallbangColor.b };
    config["penWallbangColor"] = { g_Settings.esp.penWallbangColor.r, g_Settings.esp.penWallbangColor.g, g_Settings.esp.penWallbangColor.b };
    config["penBlockedColor"] = { g_Settings.esp.penBlockedColor.r, g_Settings.esp.penBlockedColor.g, g_Settings.esp.penBlockedColor.b };

    // ESP Color Modes
    config["colorModeNameEsp"] = g_Settings.esp.colorModeNameEsp;
    config["colorModeWeaponEsp"] = g_Settings.esp.colorModeWeaponEsp;
    config["colorModeSkeleton"] = g_Settings.esp.colorModeSkeleton;
    config["colorModeBox"] = g_Settings.esp.colorModeBox;
    config["colorModeDroppedWeapon"] = g_Settings.esp.colorModeDroppedWeapon;
    config["colorModeHealth"] = g_Settings.esp.colorModeHealth;
    config["colorModeHealTextEsp"] = g_Settings.esp.colorModeHealTextEsp;
    config["colorModeArrows"] = g_Settings.esp.colorModeArrows;
    config["colorModeC4Carrier"] = g_Settings.esp.colorModeC4Carrier;
    config["colorModeMoney"] = g_Settings.esp.colorModeMoney;
    config["colorModeHelmet"] = g_Settings.esp.colorModeHelmet;
    config["colorModeDefuseKit"] = g_Settings.esp.colorModeDefuseKit;
    config["colorModePlantedC4"] = g_Settings.esp.colorModePlantedC4;
    config["colorModePlantedC4Info"] = g_Settings.esp.colorModePlantedC4Info;
    config["colorModeChineseHat"] = g_Settings.esp.colorModeChineseHat;
    config["colorModeDistanceEsp"] = g_Settings.esp.colorModeDistanceEsp;
    config["colorModeSoundEsp"] = g_Settings.esp.colorModeSoundEsp;

    // New ESP feature color modes
    config["colorModeEnemyFov"] = g_Settings.esp.colorModeEnemyFov;
    config["colorModeMovementPrediction"] = g_Settings.esp.colorModeMovementPrediction;
    config["colorModeVisibleBox"] = g_Settings.esp.colorModeVisibleBox;
    config["colorModeWallbang"] = g_Settings.esp.colorModeWallbang;

    // ESP Speeds
    config["speed"] = g_Settings.esp.speed;
    config["SpeedNameEsp"] = g_Settings.esp.speedNameEsp;
    config["SpeedWeaponEsp"] = g_Settings.esp.speedWeaponEsp;
    config["SpeedSkeleton"] = g_Settings.esp.speedSkeleton;
    config["SpeedBox"] = g_Settings.esp.speedBox;
    config["SpeedDroppedWeapon"] = g_Settings.esp.speedDroppedWeapon;
    config["SpeedHealth"] = g_Settings.esp.speedHealth;
    config["SpeedHealTextEsp"] = g_Settings.esp.speedHealTextEsp;
    config["SpeedArrows"] = g_Settings.esp.speedArrows;
    config["SpeedC4Carrier"] = g_Settings.esp.speedC4Carrier;
    config["SpeedMoney"] = g_Settings.esp.speedMoney;
    config["SpeedHelmet"] = g_Settings.esp.speedHelmet;
    config["SpeedDefuseKit"] = g_Settings.esp.speedDefuseKit;
    config["speedPlantedC4"] = g_Settings.esp.speedPlantedC4;
    config["speedPlantedC4Info"] = g_Settings.esp.speedPlantedC4Info;
    config["speedChineseHat"] = g_Settings.esp.speedChineseHat;
    config["speedDistanceEsp"] = g_Settings.esp.speedDistanceEsp;
    config["speedSoundEsp"] = g_Settings.esp.speedSoundEsp;

    // New ESP feature speeds
    config["speedEnemyFov"] = g_Settings.esp.speedEnemyFov;
    config["speedMovementPrediction"] = g_Settings.esp.speedMovementPrediction;
    config["speedVisibleBox"] = g_Settings.esp.speedVisibleBox;
    config["speedWallbang"] = g_Settings.esp.speedWallbang;

    // ESP Sizes
    config["weaponIconSize"] = g_Settings.esp.weaponIconSize;
    config["droppedWeaponIconSize"] = g_Settings.esp.droppedWeaponIconSize;
    config["c4IconSize"] = g_Settings.esp.c4IconSize;
    config["plantedC4IconSize"] = g_Settings.esp.plantedC4IconSize;
    config["helmetIconSize"] = g_Settings.esp.helmetIconSize;
    config["defuseKitIconSize"] = g_Settings.esp.defuseKitIconSize;
    config["arrowDistance"] = g_Settings.esp.arrowDistance;
    config["arrowSize"] = g_Settings.esp.arrowSize;
    config["skeletonLineThickness"] = g_Settings.esp.skeletonLineThickness;
    config["soundEspMaxDist"] = g_Settings.esp.soundEspMaxDist;
    config["soundEspMinSpeed"] = g_Settings.esp.soundEspMinSpeed;
    config["soundEspRadius"] = g_Settings.esp.soundEspRadius;
    config["soundEspSpeed"] = g_Settings.esp.soundEspSpeed;
    config["soundEspDuration"] = g_Settings.esp.soundEspDuration;

    // New ESP feature sizes & thickness
    config["enemyFovLength"] = g_Settings.esp.enemyFovLength;
    config["enemyFovThickness"] = g_Settings.esp.enemyFovThickness;
    config["movementPredictionTime"] = g_Settings.esp.movementPredictionTime;
    config["movementPredictionThickness"] = g_Settings.esp.movementPredictionThickness;
    config["box3DThickness"] = g_Settings.esp.box3DThickness;

    // ===== CHAMS =====
    config["chamsEnabled"] = g_Settings.chams.enabled;
    config["chamsWireframe"] = g_Settings.chams.wireframe;
    config["chamsWireframeAlpha"] = g_Settings.chams.wireframeAlpha;
    config["chamsVisibleColor"] = { g_Settings.chams.visibleColor.r, g_Settings.chams.visibleColor.g, g_Settings.chams.visibleColor.b };
    config["chamsVisibleAlpha"] = g_Settings.chams.visibleAlpha;
    config["chamsColorModeVisible"] = g_Settings.chams.colorModeVisible;
    config["chamsSpeedVisible"] = g_Settings.chams.speedVisible;
    config["chamsOccludedColor"] = { g_Settings.chams.occludedColor.r, g_Settings.chams.occludedColor.g, g_Settings.chams.occludedColor.b };
    config["chamsOccludedAlpha"] = g_Settings.chams.occludedAlpha;
    config["chamsColorModeOccluded"] = g_Settings.chams.colorModeOccluded;
    config["chamsSpeedOccluded"] = g_Settings.chams.speedOccluded;
    config["chamsSmoothTransition"] = g_Settings.chams.smoothTransition;
    config["chamsTransitionSpeed"] = g_Settings.chams.transitionSpeed;
    config["chamsWallbangChams"] = g_Settings.chams.wallbangChams;
    config["chamsWallbangColor"] = { g_Settings.chams.wallbangColor.r, g_Settings.chams.wallbangColor.g, g_Settings.chams.wallbangColor.b };
    config["chamsWallbangAlpha"] = g_Settings.chams.wallbangAlpha;

    // ===== AIMBOT =====
    config["AimbotEnabled"] = g_Settings.aimbot.enabled;
    config["drawFov"] = g_Settings.aimbot.drawFov;
    config["drawFovOnlyWhenActive"] = g_Settings.aimbot.drawFovOnlyWhenActive;
    config["aimbotFov"] = g_Settings.aimbot.fov;
    config["fovColor"] = { g_Settings.aimbot.fovColor.r, g_Settings.aimbot.fovColor.g, g_Settings.aimbot.fovColor.b };
    config["fovColorMode"] = g_Settings.aimbot.fovColorMode;
    config["fovColorSpeed"] = g_Settings.aimbot.fovColorSpeed;
    config["AimSmooth"] = g_Settings.aimbot.smooth;
    config["VisibilityCheck"] = g_Settings.aimbot.visibilityCheck;
    config["AutoWall"] = g_Settings.aimbot.autoWall;
    config["MinWallbangDamage"] = g_Settings.aimbot.minWallbangDamage;
    config["AutoFireEnabled"] = g_Settings.aimbot.autoFire;
    config["PredictionEnabled"] = g_Settings.aimbot.prediction;
    config["MicroJitterEnabled"] = g_Settings.aimbot.microJitter;
    config["MicroJitterIntensity"] = g_Settings.aimbot.microJitterIntensity;
    config["BoneSelector"] = static_cast<int>(g_Settings.aimbot.boneSelector);
    config["HitboxHead"] = g_Settings.aimbot.hitboxes.head;
    config["HitboxNeck"] = g_Settings.aimbot.hitboxes.neck;
    config["HitboxChest"] = g_Settings.aimbot.hitboxes.chest;
    config["HitboxStomach"] = g_Settings.aimbot.hitboxes.stomach;
    config["HitboxPelvis"] = g_Settings.aimbot.hitboxes.pelvis;
    config["HitboxArms"] = g_Settings.aimbot.hitboxes.arms;
    config["HitboxLegs"] = g_Settings.aimbot.hitboxes.legs;
    config["aimbotkey"] = static_cast<int>(g_Settings.aimbot.key);
    config["aimbotmode"] = static_cast<int>(g_Settings.aimbot.mode);
    json weaponCfgs = json::object();
    for (auto& [wid, wcfg] : g_Settings.aimbot.weaponConfigs) {
        json entry;
        entry["enabled"] = wcfg.enabled;
        entry["visibilityCheck"] = wcfg.visibilityCheck;
        entry["autoFire"] = wcfg.autoFire;
        entry["prediction"] = wcfg.prediction;
        entry["microJitter"] = wcfg.microJitter;
        entry["microJitterIntensity"] = wcfg.microJitterIntensity;
        entry["fov"] = wcfg.fov;
        entry["smooth"] = wcfg.smooth;
        entry["customHitboxes"] = wcfg.customHitboxes;
        entry["hitboxHead"] = wcfg.hitboxes.head;
        entry["hitboxNeck"] = wcfg.hitboxes.neck;
        entry["hitboxChest"] = wcfg.hitboxes.chest;
        entry["hitboxStomach"] = wcfg.hitboxes.stomach;
        entry["hitboxPelvis"] = wcfg.hitboxes.pelvis;
        entry["hitboxArms"] = wcfg.hitboxes.arms;
        entry["hitboxLegs"] = wcfg.hitboxes.legs;
        weaponCfgs[std::to_string(wid)] = entry;
    }
    config["aimbotWeaponCfgs"] = weaponCfgs;

    // ===== TRIGGERBOT =====
    config["triggerbotEnabled"] = g_Settings.triggerbot.enabled;
    config["triggerbotAutoWall"] = g_Settings.triggerbot.autoWall;
    config["triggerbotMinWallbangDamage"] = g_Settings.triggerbot.minWallbangDamage;
    config["delay"] = g_Settings.triggerbot.customDelay;
    config["triggerbotDelay"] = g_Settings.triggerbot.delayBefore;
    config["triggerbotDelayBS"] = g_Settings.triggerbot.delayAfter;
    config["triggerbotMode"] = static_cast<int>(g_Settings.triggerbot.mode);
    config["triggerbotKey"] = static_cast<int>(g_Settings.triggerbot.key);
    json triggerbotCfgs = json::object();
    for (auto& [wid, wcfg] : g_Settings.triggerbot.weaponConfigs) {
        json entry;
        entry["enabled"] = wcfg.enabled;
        entry["customDelay"] = wcfg.customDelay;
        entry["delayBefore"] = wcfg.delayBefore;
        entry["delayAfter"] = wcfg.delayAfter;
        entry["rcsEnabled"] = wcfg.rcsEnabled;
        entry["rcsStrength"] = wcfg.rcsStrength;
        triggerbotCfgs[std::to_string(wid)] = entry;
    }
    config["triggerbotWeaponCfgs"] = triggerbotCfgs;

    // ===== RCS =====
    config["rcsEnabled"] = g_Settings.rcs.enabled;
    config["rcsStrength"] = g_Settings.rcs.strength;
    config["rcsStartBullet"] = g_Settings.rcs.startBullet;
    config["rcsYawScale"] = g_Settings.rcs.yawScale;
    config["rcsPitchScale"] = g_Settings.rcs.pitchScale;

    // ===== SEMI-RAGE =====
    config["semiRageEnabled"] = g_Settings.semiRage.enabled;
    config["semiRageAutoStop"] = g_Settings.semiRage.autoStop;
    config["semiRageAutoWall"] = g_Settings.semiRage.autoWall;
    config["semiRageMinWallbangDamage"] = g_Settings.semiRage.minWallbangDamage;
    config["semiRageAutoPeek"] = g_Settings.semiRage.autoPeek;
    config["semiRageAutoSensitivity"] = g_Settings.semiRage.autoSensitivity;
    config["semiRageSensitivity"] = g_Settings.semiRage.sensitivity;
    config["semiRageMaxAimAnglePerTick"] = g_Settings.semiRage.maxAimAnglePerTick;
    config["semiRageKey"] = static_cast<int>(g_Settings.semiRage.key);
    config["semiRagePeekKey"] = static_cast<int>(g_Settings.semiRage.peekKey);
    config["semiRageMode"] = static_cast<int>(g_Settings.semiRage.mode);
    config["semiRagePeekMode"] = static_cast<int>(g_Settings.semiRage.peekMode);

    // ===== MISC =====
    config["watermarkEnabled"] = g_Settings.misc.watermark;
    config["watermarkShowFPS"] = g_Settings.misc.watermarkShowFPS;
    config["watermarkShowPing"] = g_Settings.misc.watermarkShowPing;
    config["watermarkShowTime"] = g_Settings.misc.watermarkShowTime;
    config["watermarkShowUsername"] = g_Settings.misc.watermarkShowUsername;
    config["keybindIndicator"] = g_Settings.misc.keybindIndicator;
    config["keybindPosX"] = g_Settings.keybindPos.x;
    config["keybindPosY"] = g_Settings.keybindPos.y;
    config["watermarkPosX"] = g_Settings.watermarkPos.x;
    config["watermarkPosY"] = g_Settings.watermarkPos.y;
    config["NoFlash"] = g_Settings.misc.noFlash;
    config["noSmokeEnabled"] = g_Settings.misc.noSmoke;
    config["JumpThrow"] = g_Settings.misc.jumpThrow;
    config["JumpKey"] = static_cast<int>(g_Settings.misc.jumpThrowKey);
    config["movementJumpKeyType"] = static_cast<int>(g_Settings.misc.movementJumpKey.type);
    config["movementJumpKeyVk"] = g_Settings.misc.movementJumpKey.vkCode;
    config["fakeAngles"] = g_Settings.misc.fakeAngles;
    config["AutoAccept"] = g_Settings.misc.autoAccept;
    config["watermarkTransparency"] = g_Settings.misc.watermarkTransparency;
    config["targetFPS"] = g_Settings.misc.targetFPS;

    // ===== SPOTIFY OVERLAY =====
    config["spotifyEnabled"] = SpotifyOverlay::g_enabled;
    config["spotifyShowInMenu"] = SpotifyOverlay::g_showInMenu;
    config["spotifyShowOnlyWhenPlaying"] = SpotifyOverlay::g_showOnlyWhenPlaying;
    config["spotifyShowAlbumArt"] = SpotifyOverlay::g_showAlbumArt;
    config["spotifyProtrudingArt"] = SpotifyOverlay::g_protrudingArt;
    config["spotifyShowLyrics"] = SpotifyOverlay::g_showLyrics;
    config["spotifyKaraokeEffect"] = SpotifyOverlay::g_karaokeEffect;
    config["spotifySmoothScroll"] = SpotifyOverlay::g_smoothScroll;
    config["spotifyShowControls"] = SpotifyOverlay::g_showControls;
    config["spotifyScale"] = SpotifyOverlay::g_scale;
    config["spotifyLyricOffsetMs"] = SpotifyOverlay::g_lyricOffsetMs;
    config["spotifyPosX"] = SpotifyOverlay::g_position.x;
    config["spotifyPosY"] = SpotifyOverlay::g_position.y;

    // ===== GRENADE PREDICTION =====
    config["grenadePredEnabled"] = g_Settings.grenadePred.enabled;
    config["grenadePredMode"] = g_Settings.grenadePred.mode;
    config["grenadePredKey"] = static_cast<int>(g_Settings.grenadePred.key);

    // ===== BACKTRACK =====
    config["backtrackDrawSkeleton"] = g_Settings.backtrack.drawSkeleton;
    config["backtrackSkeletonColor"] = { g_Settings.backtrack.skeletonColor.r, g_Settings.backtrack.skeletonColor.g, g_Settings.backtrack.skeletonColor.b };
    config["backtrackSkeletonThickness"] = g_Settings.backtrack.skeletonThickness;
    config["backtrackColorMode"] = g_Settings.backtrack.colorMode;
    config["backtrackColorSpeed"] = g_Settings.backtrack.colorSpeed;

    // ===== CROSSHAIR =====
    config["crosshairEnabled"] = g_Settings.crosshair.enabled;
    config["forceSniperCrosshair"] = g_Settings.crosshair.forceSniperCrosshair;
    config["crosshairLength"] = g_Settings.crosshair.length;
    config["crosshairThickness"] = g_Settings.crosshair.thickness;
    config["crosshairColorMode"] = g_Settings.crosshair.crosshairColorMode;
    config["crosshairColorSpeed"] = g_Settings.crosshair.crosshairColorSpeed;
    config["crosshairColor"] = { g_Settings.crosshair.crosshairColor.r, g_Settings.crosshair.crosshairColor.g, g_Settings.crosshair.crosshairColor.b };

    // ===== RADAR =====
    config["radarEnabled"] = g_Settings.radar.enabled;
    config["radarShowTeammates"] = g_Settings.radar.showTeammates;
    config["radarShowEnemies"] = g_Settings.radar.showEnemies;

    // ===== HIT MARKERS =====
    config["hmEnabled"] = g_Settings.hitMarkers.enabled;
    config["hmSound"] = g_Settings.hitMarkers.sound;
    config["hmDamageNumbers"] = g_Settings.hitMarkers.damageNumbers;
    config["hmWorld"] = g_Settings.hitMarkers.worldHitMarker;
    config["hmDuration"] = g_Settings.hitMarkers.duration;
    config["hmSize"] = g_Settings.hitMarkers.size;
    config["hmThickness"] = g_Settings.hitMarkers.thickness;
    config["hmGap"] = g_Settings.hitMarkers.gap;
    config["hmNumberSize"] = g_Settings.hitMarkers.numberSize;
    config["hmNumberRise"] = g_Settings.hitMarkers.numberRiseSpeed;
    config["hmNumberDuration"] = g_Settings.hitMarkers.numberDuration;
    config["hmColor"] = { g_Settings.hitMarkers.color.r,            g_Settings.hitMarkers.color.g,            g_Settings.hitMarkers.color.b };
    config["hmKillColor"] = { g_Settings.hitMarkers.killColor.r,        g_Settings.hitMarkers.killColor.g,        g_Settings.hitMarkers.killColor.b };
    config["hmDamageColor"] = { g_Settings.hitMarkers.damageNumberColor.r,g_Settings.hitMarkers.damageNumberColor.g,g_Settings.hitMarkers.damageNumberColor.b };
    config["hmHeadshotColor"] = { g_Settings.hitMarkers.headshotColor.r,    g_Settings.hitMarkers.headshotColor.g,    g_Settings.hitMarkers.headshotColor.b };

    // ===== BHOP =====
    config["bhopEnabled"] = g_Settings.bhop.enabled;
    config["bhopDelayMs"] = g_Settings.bhop.delayMs;
    config["bhopKey"] = static_cast<int>(g_Settings.bhop.key);

    // ===== VIEW MODEL =====
    config["vmEnabled"] = g_Settings.viewModel.enabled;
    config["vmFov"] = g_Settings.viewModel.fov;

    // ===== EDGE JUMP =====
    config["edgeJumpEnabled"] = g_Settings.edgeJump.enabled;
    config["edgeJumpKey"] = static_cast<int>(g_Settings.edgeJump.key);
    config["edgeJumpMode"] = g_Settings.edgeJump.mode;
    config["edgeJumpDuckInAir"] = g_Settings.edgeJump.duckInAir;
    config["edgeJumpDuckKeyType"] = static_cast<int>(g_Settings.edgeJump.duckKey.type);
    config["edgeJumpDuckKeyVk"] = g_Settings.edgeJump.duckKey.vkCode;

    // ===== SMART WEAPONS =====
    config["quickSwitchEnabled"] = g_Settings.smartWeapons.quickSwitch.enabled;
    config["quickSwitchKey"] = static_cast<int>(g_Settings.smartWeapons.quickSwitch.key);
    config["fastReloadEnabled"] = g_Settings.smartWeapons.fastReload.enabled;
    config["fastReloadKey"] = static_cast<int>(g_Settings.smartWeapons.fastReload.key);
    config["smartWeaponsKnifeKey"] = g_Settings.smartWeapons.knifeKey;
    config["smartWeaponsPrimaryKey"] = g_Settings.smartWeapons.primaryKey;
    config["smartWeaponsSecondaryKey"] = g_Settings.smartWeapons.secondaryKey;

    // ===== AUTO KNIFE =====
    config["autoKnifeEnabled"] = g_Settings.autoKnife.enabled;
    config["autoKnifeKey"] = static_cast<int>(g_Settings.autoKnife.key);
    config["autoKnifeMode"] = static_cast<int>(g_Settings.autoKnife.mode);
    config["autoKnifeDistance"] = g_Settings.autoKnife.distance;
    config["autoKnifeSmartMode"] = g_Settings.autoKnife.smartMode;
    config["autoKnifeTeamCheck"] = g_Settings.autoKnife.teamCheck;

    // ===== AUTO ZEUS =====
    config["autoZeusEnabled"] = g_Settings.autoZeus.enabled;
    config["autoZeusKey"] = static_cast<int>(g_Settings.autoZeus.key);
    config["autoZeusMode"] = static_cast<int>(g_Settings.autoZeus.mode);
    config["autoZeusDistance"] = g_Settings.autoZeus.distance;
    config["autoZeusTeamCheck"] = g_Settings.autoZeus.teamCheck;

    // ===== ANTI-AFK =====
    config["antiAfkEnabled"] = g_Settings.antiAfk.enabled;
    config["antiAfkIntervalSeconds"] = g_Settings.antiAfk.intervalSeconds;
    config["antiAfkInGameOnly"] = g_Settings.antiAfk.inGameOnly;

    // ===== SMOKE TIMER =====
    config["smokeTimerEnabled"] = g_Settings.smokeTimer.enabled;
    config["smokeShowTimer"] = g_Settings.smokeTimer.showTimer;
    config["smokeShowSmoke"] = g_Settings.smokeTimer.showSmoke;
    config["smokeShowFire"] = g_Settings.smokeTimer.showFire;
    config["smokeShowHe"] = g_Settings.smokeTimer.showHe;
    config["smokeShowFlash"] = g_Settings.smokeTimer.showFlash;
    config["smokeShowDecoy"] = g_Settings.smokeTimer.showDecoy;
    config["smokeColor"] = { g_Settings.smokeTimer.smokeColor.r, g_Settings.smokeTimer.smokeColor.g, g_Settings.smokeTimer.smokeColor.b };
    config["fireColor"] = { g_Settings.smokeTimer.fireColor.r,  g_Settings.smokeTimer.fireColor.g,  g_Settings.smokeTimer.fireColor.b };
    config["heColor"] = { g_Settings.smokeTimer.heColor.r,    g_Settings.smokeTimer.heColor.g,    g_Settings.smokeTimer.heColor.b };
    config["flashColor"] = { g_Settings.smokeTimer.flashColor.r, g_Settings.smokeTimer.flashColor.g, g_Settings.smokeTimer.flashColor.b };
    config["decoyColor"] = { g_Settings.smokeTimer.decoyColor.r, g_Settings.smokeTimer.decoyColor.g, g_Settings.smokeTimer.decoyColor.b };
    config["smokeShowIcon"] = g_Settings.smokeTimer.showIcon;
    config["smokeShowBackground"] = g_Settings.smokeTimer.showBackground;
    config["smokeShowBar"] = g_Settings.smokeTimer.showProgressBar;
    config["smokeShowDistance"] = g_Settings.smokeTimer.showDistance;
    config["smokeShowCircle"] = g_Settings.smokeTimer.showWorldCircle;
    config["smokeShowWarning"] = g_Settings.smokeTimer.showWarning;
    config["smokeShowTrajectory"] = g_Settings.smokeTimer.showTrajectory;
    config["smokeScale"] = g_Settings.smokeTimer.scale;

    // ===== HIT SOUND =====
    config["hitSoundEnabled"] = g_Settings.hitSound.hitSoundEnabled;
    config["killSoundEnabled"] = g_Settings.hitSound.killSoundEnabled;
    config["hitSoundIndex"] = g_Settings.hitSound.hitSoundIndex;
    config["killSoundIndex"] = g_Settings.hitSound.killSoundIndex;
    config["hitSoundVolume"] = g_Settings.hitSound.volume;

    // ===== STREAM PROOF =====
    config["streamProofEnabled"] = g_Settings.streamProof.enabled;

    // ===== DISCORD RPC =====
    config["discordEnabled"] = g_Settings.discord.enabled;
    config["discordShowElapsed"] = g_Settings.discord.showElapsed;
    config["discordShowState"] = g_Settings.discord.showState;
    config["discordClientId"] = std::string(g_Settings.discord.clientId);
    config["discordDetails"] = std::string(g_Settings.discord.details);
    config["discordState"] = std::string(g_Settings.discord.state);
    config["discordLargeImg"] = std::string(g_Settings.discord.largeImage);
    config["discordLargeTxt"] = std::string(g_Settings.discord.largeText);
    config["discordSmallImg"] = std::string(g_Settings.discord.smallImage);
    config["discordSmallTxt"] = std::string(g_Settings.discord.smallText);

    // ===== GUI SETTINGS =====
    config["titleEffect"] = g_title_effect;
    config["titleEffectColor"] = { g_title_effect_color.x, g_title_effect_color.y, g_title_effect_color.z, g_title_effect_color.w };
    config["titleGlowIntensity"] = g_title_glow_intensity;
    config["disableAnimations"] = g_disable_animations;
    config["soundEffects"] = g_sound_effects;
    config["fatalityMouseEffect"] = g_fatality_mouse_effect;
    config["menuEffects"] = { g_menu_effects[0], g_menu_effects[1] };
    config["menuAccentColor"] = { g_menu_accent.x, g_menu_accent.y, g_menu_accent.z, g_menu_accent.w };
    config["menuBackgroundColor"] = { g_menu_background_color.x, g_menu_background_color.y, g_menu_background_color.z, g_menu_background_color.w };
    config["sidebarBackgroundColor"] = { g_sidebar_background_color.x, g_sidebar_background_color.y, g_sidebar_background_color.z, g_sidebar_background_color.w };
    config["childBackgroundColor"] = { g_child_background_color.x, g_child_background_color.y, g_child_background_color.z, g_child_background_color.w };
    config["controlBackgroundColor"] = { g_control_background_color.x, g_control_background_color.y, g_control_background_color.z, g_control_background_color.w };
    config["popupBackgroundColor"] = { g_popup_background_color.x, g_popup_background_color.y, g_popup_background_color.z, g_popup_background_color.w };
    config["lineColor"] = { g_line_color.x, g_line_color.y, g_line_color.z, g_line_color.w };
    config["iconColor"] = { g_icon_color.x, g_icon_color.y, g_icon_color.z, g_icon_color.w };
    config["inactiveColor"] = { g_inactive_color.x, g_inactive_color.y, g_inactive_color.z, g_inactive_color.w };
    config["normalColor"] = { g_normal_color.x, g_normal_color.y, g_normal_color.z, g_normal_color.w };
    config["checkboxBackgroundColor"] = { g_checkbox_background_color.x, g_checkbox_background_color.y, g_checkbox_background_color.z, g_checkbox_background_color.w };
    config["checkboxActiveColor"] = { g_checkbox_active_color.x, g_checkbox_active_color.y, g_checkbox_active_color.z, g_checkbox_active_color.w };
    config["checkboxKnobColor"] = { g_checkbox_knob_color.x, g_checkbox_knob_color.y, g_checkbox_knob_color.z, g_checkbox_knob_color.w };
    config["checkboxDisabledParticleColor"] = { g_checkbox_disabled_particle_color.x, g_checkbox_disabled_particle_color.y, g_checkbox_disabled_particle_color.z, g_checkbox_disabled_particle_color.w };
    config["sliderBackgroundColor"] = { g_slider_background_color.x, g_slider_background_color.y, g_slider_background_color.z, g_slider_background_color.w };
    config["sliderActiveColor"] = { g_slider_active_color.x, g_slider_active_color.y, g_slider_active_color.z, g_slider_active_color.w };
    config["sliderKnobColor"] = { g_slider_knob_color.x, g_slider_knob_color.y, g_slider_knob_color.z, g_slider_knob_color.w };
    config["particleColor"] = { g_particle_color.x, g_particle_color.y, g_particle_color.z, g_particle_color.w };

    // ===== WATERMARK THEME =====
    config["wtBackground"] = { g_Settings.watermarkTheme.background.x, g_Settings.watermarkTheme.background.y, g_Settings.watermarkTheme.background.z, g_Settings.watermarkTheme.background.w };
    config["wtAccent"] = { g_Settings.watermarkTheme.accent.x,     g_Settings.watermarkTheme.accent.y,     g_Settings.watermarkTheme.accent.z,     g_Settings.watermarkTheme.accent.w };
    config["wtBrand"] = { g_Settings.watermarkTheme.brand.x,      g_Settings.watermarkTheme.brand.y,      g_Settings.watermarkTheme.brand.z,      g_Settings.watermarkTheme.brand.w };
    config["wtLabel"] = { g_Settings.watermarkTheme.label.x,      g_Settings.watermarkTheme.label.y,      g_Settings.watermarkTheme.label.z,      g_Settings.watermarkTheme.label.w };
    config["wtValue"] = { g_Settings.watermarkTheme.value.x,      g_Settings.watermarkTheme.value.y,      g_Settings.watermarkTheme.value.z,      g_Settings.watermarkTheme.value.w };
    config["wtDot"] = { g_Settings.watermarkTheme.dot.x,        g_Settings.watermarkTheme.dot.y,        g_Settings.watermarkTheme.dot.z,        g_Settings.watermarkTheme.dot.w };
    config["wtBorder"] = { g_Settings.watermarkTheme.border.x,     g_Settings.watermarkTheme.border.y,     g_Settings.watermarkTheme.border.z,     g_Settings.watermarkTheme.border.w };

    // ===== KEYBIND THEME =====
    config["ktBackground"] = { g_Settings.keybindTheme.background.x,    g_Settings.keybindTheme.background.y,    g_Settings.keybindTheme.background.z,    g_Settings.keybindTheme.background.w };
    config["ktAccent"] = { g_Settings.keybindTheme.accent.x,        g_Settings.keybindTheme.accent.y,        g_Settings.keybindTheme.accent.z,        g_Settings.keybindTheme.accent.w };
    config["ktGlow"] = { g_Settings.keybindTheme.glow.x,          g_Settings.keybindTheme.glow.y,          g_Settings.keybindTheme.glow.z,          g_Settings.keybindTheme.glow.w };
    config["ktTextPrimary"] = { g_Settings.keybindTheme.textPrimary.x,   g_Settings.keybindTheme.textPrimary.y,   g_Settings.keybindTheme.textPrimary.z,   g_Settings.keybindTheme.textPrimary.w };
    config["ktTextSecondary"] = { g_Settings.keybindTheme.textSecondary.x, g_Settings.keybindTheme.textSecondary.y, g_Settings.keybindTheme.textSecondary.z, g_Settings.keybindTheme.textSecondary.w };
    config["ktBorder"] = { g_Settings.keybindTheme.border.x,        g_Settings.keybindTheme.border.y,        g_Settings.keybindTheme.border.z,        g_Settings.keybindTheme.border.w };

    // ===== GUI COLORS =====
    config["bgColor"] = { Theme::Background.x,          Theme::Background.y,          Theme::Background.z,          Theme::Background.w };
    config["tabInactiveColor"] = { g_Settings.colors.tabInactive.x,         g_Settings.colors.tabInactive.y,         g_Settings.colors.tabInactive.z,         g_Settings.colors.tabInactive.w };
    config["tabHoveredColor"] = { g_Settings.colors.tabHovered.x,          g_Settings.colors.tabHovered.y,          g_Settings.colors.tabHovered.z,          g_Settings.colors.tabHovered.w };
    config["tabActiveColor"] = { g_Settings.colors.tabActive.x,           g_Settings.colors.tabActive.y,           g_Settings.colors.tabActive.z,           g_Settings.colors.tabActive.w };
    config["checkboxActive"] = { g_Settings.colors.checkboxActive.x,      g_Settings.colors.checkboxActive.y,      g_Settings.colors.checkboxActive.z,      g_Settings.colors.checkboxActive.w };
    config["Framebc"] = { g_Settings.colors.frameBackground.x,     g_Settings.colors.frameBackground.y,     g_Settings.colors.frameBackground.z,     g_Settings.colors.frameBackground.w };
    config["FrameHover"] = { g_Settings.colors.frameHover.x,          g_Settings.colors.frameHover.y,          g_Settings.colors.frameHover.z,          g_Settings.colors.frameHover.w };
    config["buttonColor"] = { g_Settings.colors.button.x,              g_Settings.colors.button.y,              g_Settings.colors.button.z,              g_Settings.colors.button.w };
    config["watermarkTextColor"] = { g_Settings.colors.watermarkText.x,       g_Settings.colors.watermarkText.y,       g_Settings.colors.watermarkText.z,       g_Settings.colors.watermarkText.w };
    config["watermarkBackGroundColor"] = { g_Settings.colors.watermarkBackground.x, g_Settings.colors.watermarkBackground.y, g_Settings.colors.watermarkBackground.z, g_Settings.colors.watermarkBackground.w };

    // ===== GLOBAL CHECKBOX KEYBINDS =====
    g_CheckboxKeybindRegistry.Save(config);

    outFile << config.dump(4);
    outFile.close();
    RefreshConfigList();

    std::string cfgName = fs::path(filePath).stem().string();
    std::string cfgContent = config.dump(4);
    std::thread([cfgName, cfgContent]() {
        CloudConfig::Upload(cfgName, cfgContent);
        }).detach();
}