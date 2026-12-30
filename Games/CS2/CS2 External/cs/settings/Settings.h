#pragma once
#include <Windows.h>
#include <unordered_map>
#include "../render/render.h"
#include "../../ImGui/imgui.h"
#include "Theme.h"

// ===== ENUMS =====
enum ColorMode {
    Static = 0,
    Rainbow = 1,
    Pulse = 2
};

enum class BoneSelection {
    Head = 0,
    Body = 1,
    Nearby = 2,
    Smart = 3,
    MultiHitbox = 4
};

struct HitboxSelection {
    bool head = true;
    bool neck = false;
    bool chest = true;
    bool stomach = false;
    bool pelvis = false;
    bool arms = false;
    bool legs = false;

    bool AnySelected() const {
        return head || neck || chest || stomach || pelvis || arms || legs;
    }
};

enum class AimbotMode {
    Always = 0,
    Hold = 1,
    Toggle = 2
};

enum class TriggerbotMode {
    Always = 0,
    Hold = 1,
    Toggle = 2
};

enum class SemiRageMode {
    Hold = 0,
    Toggle = 1
};

enum class AutoPeekMode {
    Hold = 0,
    Toggle = 1
};

// ===== MOVEMENT JUMP KEY =====
enum class JumpKeyType {
    None = 0,
    Keyboard,
    MouseWheelUp,
    MouseWheelDown
};

struct JumpKey {
    JumpKeyType type = JumpKeyType::Keyboard;
    int vkCode = VK_SPACE;

    bool IsValid() const { return type != JumpKeyType::None; }
    bool IsKeyboard() const { return type == JumpKeyType::Keyboard; }
    bool IsWheelUp() const { return type == JumpKeyType::MouseWheelUp; }
    bool IsWheelDown() const { return type == JumpKeyType::MouseWheelDown; }
    bool IsWheel() const { return IsWheelUp() || IsWheelDown(); }
};

// ===== PER-WEAPON CONFIG =====
struct WeaponAimConfig {
    bool enabled = false;
    bool visibilityCheck = false;
	bool autoFire = false;
	bool prediction = false;
	bool microJitter = false;
	float microJitterIntensity = 0.3f;
    float fov = 30.0f;
    float smooth = 1.0f;
    bool customHitboxes = false;
    HitboxSelection hitboxes;
};

struct WeaponTriggerConfig {
	bool enabled = false;
	bool customDelay = false;
	float delayBefore = 2.0f;
	float delayAfter = 100.0f;
	bool rcsEnabled = false;
	float rcsStrength = 30.0f;
};

// ===== ESTRUCTURA PRINCIPAL =====
struct AppSettings {

    // ===== ESP =====
    struct ESP {
        bool enabled = false;
        bool showPreview = true;
        bool health = false;
        bool nameEsp = false;
        bool weaponEsp = false;
        bool healTextEsp = false;
        bool skeleton = false;
        bool box = false;
        bool droppedWeapon = false;
        bool useWeaponIcons = false;
        bool useDroppedWeaponIcons = false;
        bool outOfFovArrows = false;
        bool arrowOverlapPrevention = true;
        bool c4Carrier = false;
        bool useC4Icon = false;
        bool money = false;
        bool helmet = false;
        bool useHelmetIcon = false;
        bool defuseKit = false;
        bool useDefuseKitIcon = false;
        bool plantedC4 = false;
		bool plantedC4Info = false;
        bool usePlantedC4Icon = false;
        bool showPlantedC4Site = false;
        bool showPlantedC4Timer = false;
        bool showPlantedC4DefuseStatus = false;
        bool showPlantedC4DefuseTime = false;
        bool espOutline = false;
        bool chineseHat = false;
        bool healthBarColorByHp = false;
        bool distanceEsp = false;
        bool soundEsp = false;
        bool enemyFovIndicator = false;
        bool movementPrediction = false;
        bool box3D = false;
        bool visibleCheck = false;

        // ===== AUTO-WALL ESP =====
        bool wallbangEsp = false;        // master: calcula estado penetrable por enemigo
        bool wallbangDamage = false;     // texto "~X dmg" estimado
        bool wallbangIcon = false;       // indicador en esquina del box
        bool wallbangSkeleton = false;   // skeleton atenuado para penetrables
        RGBs wallbangColor{ 1.0f, 0.55f, 0.0f };
        int colorModeWallbang = Static;
        float speedWallbang = 0.5f;
        bool penIndicator = false;        // círculo en la mira: estado de penetración
        float penIndicatorRadius = 16.0f; // tamaño del círculo (px)
        float penIndicatorRange = 2000.0f;// alcance del rayo (u)
        RGBs penWallbangColor{ 0.2f, 1.0f, 0.5f };
        RGBs penBlockedColor{ 1.0f, 0.25f, 0.2f };
        bool penIndicatorDamage = false;  // "~X dmg" bajo el círculo
        bool penIndicatorIgnoreEnemy = false; // ON: marca cualquier superficie penetrable; OFF: solo si golpea enemigo

        // Player Flags
        bool playerFlags = false;
        bool flagScoped = true;
        bool flagFlashed = true;
        bool flagDucking = true;
        bool flagReloading = true;
        bool flagDefusing = true;
        bool flagPlanting = true;
        RGBs playerFlagsColor{ 1.0f, 1.0f, 1.0f };
        int colorModePlayerFlags = Static;
        float speedPlayerFlags = 0.5f;
        float playerFlagsFontSize = 12.0f;

        // Colors
        RGBs white{ 1.0f, 1.0f, 1.0f };
        RGBs skeletonColor{ 1.0f, 1.0f, 1.0f };
        RGBs boxColor{ 1.0f, 1.0f, 1.0f };
        RGBs healthColor{ 1.0f, 1.0f, 1.0f };
        RGBs nameColor{ 1.0f, 1.0f, 1.0f };
        RGBs weaponColor{ 1.0f, 1.0f, 1.0f };
        RGBs healTextColor{ 1.0f, 1.0f, 1.0f };
        RGBs droppedWeaponColor{ 1.0f, 1.0f, 1.0f };
        RGBs arrowColor{ 1.0f, 1.0f, 1.0f };
        RGBs c4CarrierColor{ 1.0f, 1.0f, 1.0f };
        RGBs moneyColor{ 1.0f, 1.0f, 1.0f };
        RGBs helmetColor{ 1.0f, 1.0f, 1.0f };
        RGBs defuseKitColor{ 1.0f, 1.0f, 1.0f };
        RGBs plantedC4Color = { 1.0f, 1.0f, 1.0f };
        RGBs plantedC4InfoColor = { 1.0f, 1.0f, 1.0f };
        RGBs chineseHatColor{ 1.0f, 1.0f, 1.0f };
		RGBs distanceColor{ 1.0f, 1.0f, 1.0f };
        RGBs soundEspColor{ 1.0f, 1.0f, 1.0f };
        RGBs enemyFovColor{ 1.0f, 1.0f, 1.0f };
        RGBs movementPredictionColor{ 1.0f, 1.0f, 1.0f };
        RGBs visibleBoxColor{ 0.0f, 1.0f, 0.0f }; // green by default, like DragonBurn

        // Color Modes
        int colorModeNameEsp = Static;
        int colorModeWeaponEsp = Static;
        int colorModeSkeleton = Static;
        int colorModeBox = Static;
        int colorModeHealth = Static;
        int colorModeHealTextEsp = Static;
        int colorModeDroppedWeapon = Static;
        int colorModeArrows = Static;
        int colorModeC4Carrier = Static;
        int colorModeMoney = Static;
        int colorModeHelmet = Static;
        int colorModeDefuseKit = Static;
        int colorModePlantedC4 = Static;
        int colorModePlantedC4Info = Static;
        int colorModeChineseHat = Static;
		int colorModeDistanceEsp = Static;
		int colorModeSoundEsp = Static;
        int colorModeEnemyFov = Static;
        int colorModeMovementPrediction = Static;
        int colorModeVisibleBox = Static;

        // Speeds
        float speed = 0.5f;
        float speedNameEsp = 0.5f;
        float speedWeaponEsp = 0.5f;
        float speedSkeleton = 0.5f;
        float speedBox = 0.5f;
        float speedHealth = 0.5f;
        float speedHealTextEsp = 0.5f;
        float speedDroppedWeapon = 0.5f;
        float speedArrows = 0.5f;
        float speedC4Carrier = 0.5f;
        float speedMoney = 0.5f;
        float speedHelmet = 0.5f;
        float speedDefuseKit = 0.5f;
        float speedPlantedC4 = 0.5f;
        float speedPlantedC4Info = 0.5f;
        float speedChineseHat = 0.5f;
		float speedDistanceEsp = 0.5f;
        float speedSoundEsp = 0.5f;
        float speedEnemyFov = 0.5f;
        float speedMovementPrediction = 0.5f;
        float speedVisibleBox = 0.5f;

        // Sizes & Thickness
        float skeletonLineThickness = 2.0f;
        float arrowSize = 15.0f;
        float arrowDistance = 100.0f;
        float weaponIconSize = 10.0f;
        float droppedWeaponIconSize = 10.0f;
        float c4IconSize = 15.0f;
        float plantedC4IconSize = 20.0f;
        float helmetIconSize = 15.0f;
        float defuseKitIconSize = 15.0f;
        float soundEspMaxDist = 20.0f;      // meters
        float soundEspMinSpeed = 60.0f;      // hammer units/sec
        float soundEspRadius = 40.0f;     // max ring radius in pixels
        float soundEspSpeed = 1.0f;         // pulse speed
        float soundEspDuration = 1.0f;      // ring lifetime in seconds
        
        // New ESP feature sizes & thickness
        float enemyFovLength = 100.0f;
        float enemyFovThickness = 2.0f;
        float movementPredictionTime = 0.5f;
        float movementPredictionThickness = 2.0f;
        float box3DThickness = 1.5f;
    } esp;

    // ===== CHAMS =====
    struct Chams {
        bool enabled = false;
        bool wireframe = false;
        float wireframeAlpha = 1.0f;
        RGBs visibleColor{ 0.0f, 0.86f, 0.31f }; // green
        float visibleAlpha = 1.0f;
        int colorModeVisible = Static;
        float speedVisible = 0.5f;

        RGBs occludedColor{ 0.86f, 0.20f, 0.20f }; // red
        float occludedAlpha = 0.6f;
        int colorModeOccluded = Static;
        float speedOccluded = 0.5f;

        // Occluded pero alcanzable por penetración (wallbangable)
        bool wallbangChams = false;
        RGBs wallbangColor{ 1.0f, 0.6f, 0.0f }; // orange
        float wallbangAlpha = 0.6f;

        bool smoothTransition = true;
        float transitionSpeed = 10.0f;
    } chams;

    // ===== AIMBOT =====
    struct Aimbot {
        bool enabled = false;
		bool drawFov = false;
		bool drawFovOnlyWhenActive = false;
        RGBs fovColor = RGBs(1.0f, 1.0f, 1.0f);
        int fovColorMode = Static;
        float fovColorSpeed = 0.5f;
        bool visibilityCheck = false;
        bool autoWall = false;
        float minWallbangDamage = 10.0f; // shared gate for all auto-wall features
        bool autoFire = false;
        bool prediction = false;
        bool microJitter = false;
        float microJitterIntensity = 0.3f;
        float fov = 30.0f;
        float smooth = 1.0f;
        ImGuiKey key = ImGuiKey_None;
        AimbotMode mode = AimbotMode::Always;
        BoneSelection boneSelector = BoneSelection::Head;
        HitboxSelection hitboxes;
        std::unordered_map<uint16_t, WeaponAimConfig> weaponConfigs;

        HitboxSelection GetEffectiveHitboxes(uint16_t weaponId) const {
            auto it = weaponConfigs.find(weaponId);
            if (it != weaponConfigs.end() && it->second.enabled && it->second.customHitboxes)
                return it->second.hitboxes;
            return hitboxes;
        }

        BoneSelection GetEffectiveBoneSelector(uint16_t weaponId) const {
            auto it = weaponConfigs.find(weaponId);
            if (it != weaponConfigs.end() && it->second.enabled && it->second.customHitboxes)
                return BoneSelection::MultiHitbox;
            return boneSelector;
        }

        float GetEffectiveFov(uint16_t weaponId) const {
            auto it = weaponConfigs.find(weaponId);
            if (it != weaponConfigs.end() && it->second.enabled)
                return it->second.fov;
            return fov;
        }

        float GetEffectiveSmooth(uint16_t weaponId) const {
            auto it = weaponConfigs.find(weaponId);
            if (it != weaponConfigs.end() && it->second.enabled)
                return it->second.smooth;
            return smooth;
        }

        bool GetEffectiveVisCheck(uint16_t weaponId) const {
            auto it = weaponConfigs.find(weaponId);
            if (it != weaponConfigs.end() && it->second.enabled)
                return it->second.visibilityCheck;
            return visibilityCheck;
        }

        bool GetEffectiveAutoFire(uint16_t weaponId) const {
            auto it = weaponConfigs.find(weaponId);
            if (it != weaponConfigs.end() && it->second.enabled)
                return it->second.autoFire;
            return autoFire;
        }

        bool GetEffectivePrediction(uint16_t weaponId) const {
            auto it = weaponConfigs.find(weaponId);
            if (it != weaponConfigs.end() && it->second.enabled)
                return it->second.prediction;
            return prediction;
        }

        bool GetEffectiveMicroJitter(uint16_t weaponId) const {
            auto it = weaponConfigs.find(weaponId);
            if (it != weaponConfigs.end() && it->second.enabled)
                return it->second.microJitter;
            return microJitter;
        }

        float GetEffectiveMicroJitterIntensity(uint16_t weaponId) const {
            auto it = weaponConfigs.find(weaponId);
            if (it != weaponConfigs.end() && it->second.enabled)
                return it->second.microJitterIntensity;
            return microJitterIntensity;
        }

    } aimbot;

    // ===== TRIGGERBOT =====
    struct Triggerbot {
        bool enabled = false;
        bool autoWall = false;
        float minWallbangDamage = 10.0f;
        bool customDelay = false;
        float delayBefore = 2.0f;
        float delayAfter = 100.0f;
        ImGuiKey key = ImGuiKey_None;
        TriggerbotMode mode = TriggerbotMode::Always;
        std::unordered_map<uint16_t, WeaponTriggerConfig> weaponConfigs;

        float GetEffectiveDelayBefore(uint16_t weaponId) const {
            auto it = weaponConfigs.find(weaponId);
            if (it != weaponConfigs.end() && it->second.enabled && it->second.customDelay)
                return it->second.delayBefore;
            return delayBefore;
        }

        float GetEffectiveDelayAfter(uint16_t weaponId) const {
            auto it = weaponConfigs.find(weaponId);
            if (it != weaponConfigs.end() && it->second.enabled && it->second.customDelay)
                return it->second.delayAfter;
            return delayAfter;
        }

        bool GetEffectiveCustomDelay(uint16_t weaponId) const {
            auto it = weaponConfigs.find(weaponId);
            if (it != weaponConfigs.end() && it->second.enabled)
                return it->second.customDelay;
            return customDelay;
        }
    } triggerbot;

    // ===== AUTO KNIFE =====
    struct AutoKnife {
        bool enabled = false;
        ImGuiKey key = ImGuiKey_None;
        TriggerbotMode mode = TriggerbotMode::Always;
        float distance = 70.0f;
        bool smartMode = true; // Auto backstab (right-click) or slash (left-click)
        bool teamCheck = true;
    } autoKnife;

    // ===== AUTO ZEUS =====
    struct AutoZeus {
        bool enabled = false;
        ImGuiKey key = ImGuiKey_None;
        TriggerbotMode mode = TriggerbotMode::Always;
        float distance = 150.0f;
        bool teamCheck = true;
    } autoZeus;

	// ===== RCS =====
    struct RCS {
        bool enabled = false;
        float strength = 100.0f;
        int startBullet = 1;
        float yawScale = 1.0f;
        float pitchScale = 1.0f;
    } rcs;

	// ===== SEMI-RAGE =====
    struct SemiRage {
        bool         enabled = false;
        bool         autoStop = false;
        bool         autoWall = false;
        float        minWallbangDamage = 10.0f;
        bool         autoPeek = false;
        bool         peekActiveState = false;
        bool         peekJustFired = false;
        bool         autoSensitivity = true;
        float        sensitivity = 1.0f;
        float        maxAimAnglePerTick = 8.0f;
        ImGuiKey     key = ImGuiKey_None;
        ImGuiKey     peekKey = ImGuiKey_None;
        SemiRageMode mode = SemiRageMode::Hold;
        AutoPeekMode peekMode = AutoPeekMode::Hold;
    } semiRage;

    // ===== MISC =====
    struct Misc {
        bool watermark = false;
        bool watermarkShowFPS = true;
        bool watermarkShowPing = true;
        bool watermarkShowTime = true;
        bool watermarkShowUsername = true;
        bool keybindIndicator = false;
        bool noFlash = false;
        bool noSmoke = false;
        bool jumpThrow = false;
        bool fakeAngles = false;
        bool autoAccept = false;
        ImGuiKey jumpThrowKey = static_cast<ImGuiKey>(VK_XBUTTON1);
        JumpKey movementJumpKey;
        float watermarkTransparency = 0.9f;

        float targetFPS = 144.0f;
    } misc;

    // ===== SPECTATOR LIST =====
    struct SpectatorList {
        bool enabled = false;
        bool showMode = false;
        RGBs textColor{ 1.0f, 1.0f, 1.0f };
        ImVec4 bgColor{ 0.05f, 0.05f, 0.1f, 0.75f };
        float posX = 20.0f;
        float posY = 200.0f;
    } spectatorList;

    // ===== GRENADE PREDICTION =====
    struct GrenadePred {
        bool     enabled = false;
        int      mode = 0;    // 0 = Always, 1 = Hold
        ImGuiKey key = ImGuiKey_None;
    } grenadePred;

    // ===== BACKTRACK =====
    struct Backtrack {
        bool        drawSkeleton = false;
        RGBs        skeletonColor{ 0.5f, 0.8f, 1.0f };
        float       skeletonThickness = 2.0f;
        int         colorMode = Static;
        float       colorSpeed = 0.5f;
    } backtrack;

    // ===== CROSSHAIR =====
    struct Crosshair {
        bool enabled = false;
        bool forceSniperCrosshair = false;
        float length = 5.0f;
        float thickness = 1.0f;
        RGBs crosshairColor = RGBs(1.0f, 1.0f, 1.0f);
        int crosshairColorMode = Static;
        float crosshairColorSpeed = 0.5f;
    } crosshair;

    // ===== RADAR =====
    struct Radar {
        bool enabled = false;
        bool showTeammates = false;
        bool showEnemies = true;
    } radar;

    // ===== HIT MARKERS / DAMAGE NUMBERS =====
    struct HitMarkers {
        bool enabled = false;
        bool sound = false;
        bool damageNumbers = false;
        bool worldHitMarker = false;
        float duration = 0.6f;
        float size = 12.0f;
        float thickness = 2.0f;
        float gap = 4.0f;
        float numberSize = 16.0f;
        float numberRiseSpeed = 50.0f;
        float numberDuration = 1.4f;
        RGBs color { 1.0f, 1.0f, 1.0f };
        RGBs killColor { 1.0f, 0.35f, 0.35f };
        RGBs damageNumberColor { 1.0f, 0.85f, 0.20f };
        RGBs headshotColor { 1.0f, 0.30f, 0.30f };
        bool useGameEvents = true; // Use game events if available, fallback to health polling
        bool attackerVerification = false; // Disabled by default for testing - only count hits when local player recently fired
    } hitMarkers;

    // ===== BHOP =====
    struct BHop {
        bool enabled = false;
        int  delayMs = 8;
        ImGuiKey key = static_cast<ImGuiKey>(VK_SPACE);
        bool useForceJump = true; // Always enabled internally
        bool useStrafeOptimization = true; // Always enabled internally
        bool useMultiMethodGroundDetection = true; // Always enabled internally
    } bhop;

    // ===== VIEW MODEL =====
    struct ViewModel {
        bool enabled = false;
        int  fov = 90;
    } viewModel;

    // ===== EDGE JUMP =====
    struct EdgeJump {
        bool enabled = false;
        ImGuiKey key = ImGuiKey_None;
        int mode = 2; // 0 = Hold, 1 = Toggle, 2 = Always (matches ui::Keybind mode values)
        bool duckInAir = true;
        JumpKey duckKey{ JumpKeyType::Keyboard, VK_CONTROL }; // in-game duck key for duck-in-air simulation
    } edgeJump;

    // ===== SMART WEAPONS =====
    struct SmartWeapons {
        struct QuickSwitch {
            bool enabled = false;
            ImGuiKey key = ImGuiKey_None;
        } quickSwitch;

        struct FastReload {
            bool enabled = false;
            ImGuiKey key = ImGuiKey_None;
        } fastReload;

        int knifeKey = 0x33;       // default in-game knife slot ('3')
        int primaryKey = 0x31;     // default in-game primary slot ('1')
        int secondaryKey = 0x32;   // default in-game secondary slot ('2')
    } smartWeapons;

    // ===== ANTI-AFK =====
    struct AntiAFK {
        bool enabled = false;
        int intervalSeconds = 5;
        bool inGameOnly = true;
    } antiAfk;

    // ===== GRENADE TIMERS =====
    struct SmokeTimer {
        bool enabled = false;
        bool showTimer = true;
        bool showSmoke = true;
        bool showFire = true;
        bool showHe = true;
        bool showFlash = true;
        bool showDecoy = true;
        RGBs smokeColor{ 0.5f, 0.8f, 1.0f };
        RGBs fireColor{ 1.0f, 0.5f, 0.0f };
        RGBs heColor{ 1.0f, 1.0f, 0.2f };
        RGBs flashColor{ 0.2f, 1.0f, 0.8f };
        RGBs decoyColor{ 1.0f, 0.4f, 0.8f };
        // Premium card style
        bool showIcon = true;
        bool showBackground = true;
        bool showProgressBar = true;
        bool showDistance = true;
        bool showWorldCircle = true;
        bool showWarning = true;
        bool showTrajectory = true;
        float scale = 1.0f;
    } smokeTimer;

    // ===== HIT SOUND =====
    struct HitSound {
        bool hitSoundEnabled = false;
        bool killSoundEnabled = false;
        int hitSoundIndex = 0;
        int killSoundIndex = 0;
        float volume = 0.5f;
    } hitSound;

    // ===== SKINS =====
    // ===== STREAM PROOF =====
    struct StreamProof {
        bool enabled = false;
    } streamProof;

    // ===== DISCORD RPC =====
    struct DiscordRPC {
        bool enabled = false;
        bool showElapsed = true;
        bool showState = true;
        char clientId[32]  = "1554264544736448643";
        char details[128]  = "Playing Counter-Strike 2";
        char state[128]    = "Powered by SunSet";
        char largeImage[64]= "sunset";
        char largeText[64] = "SunSet CS2";
        char smallImage[64]= "cs2";
        char smallText[64] = "CS2 External";
    } discord;

    // ===== GUI COLORS (synced from Theme) =====
    struct Colors {
        ImVec4 shellTop{ 8 / 255.0f, 5 / 255.0f, 10 / 255.0f, 1.0f };
        ImVec4 shellBottom{ 20 / 255.0f, 9 / 255.0f, 15 / 255.0f, 1.0f };
        ImVec4 accentBlue{ 255 / 255.0f, 120 / 255.0f, 30 / 255.0f, 1.0f };
        ImVec4 accentCyan{ 255 / 255.0f, 170 / 255.0f, 60 / 255.0f, 1.0f };
        ImVec4 accentPurple{ 210 / 255.0f, 60 / 255.0f, 110 / 255.0f, 1.0f };
        ImVec4 accentSecondary{ 200 / 255.0f, 170 / 255.0f, 150 / 255.0f, 1.0f };
        ImVec4 tabInactive{ 0.20f, 0.08f, 0.06f, 0.35f };
        ImVec4 tabHovered{ 0.30f, 0.12f, 0.07f, 0.55f };
        ImVec4 tabActive{ 0.38f, 0.16f, 0.08f, 0.75f };
        ImVec4 frameBackground{ 0.12f, 0.05f, 0.03f, 0.42f };
        ImVec4 frameHover{ 0.28f, 0.12f, 0.05f, 0.55f };
        ImVec4 button{ 40 / 255.0f, 16 / 255.0f, 8 / 255.0f, 240 / 255.0f };
        ImVec4 checkboxActive{ 255 / 255.0f, 140 / 255.0f, 40 / 255.0f, 255 / 255.0f };
        ImVec4 watermarkText{ 255 / 255.0f, 140 / 255.0f, 40 / 255.0f, 1.0f };
        ImVec4 watermarkBackground{ 10 / 255.0f, 6 / 255.0f, 9 / 255.0f, 0.90f };

        // Sync colors from Theme system
        void SyncFromTheme();
    } colors;

    // ===== WATERMARK THEME =====
    struct WatermarkTheme {
        ImVec4 background{ 17 / 255.0f, 20 / 255.0f, 24 / 255.0f, 0.85f };
        ImVec4 accent{ 255 / 255.0f, 140 / 255.0f, 40 / 255.0f, 1.0f };
        ImVec4 brand{ 1.0f, 1.0f, 1.0f, 1.0f };
        ImVec4 label{ 0.55f, 0.58f, 0.62f, 1.0f };
        ImVec4 value{ 0.27f, 0.85f, 0.37f, 1.0f };
        ImVec4 dot{ 0.27f, 0.85f, 0.37f, 1.0f };
        ImVec4 border{ 0.25f, 0.27f, 0.30f, 0.25f };
    } watermarkTheme;

    // ===== WATERMARK POSITION =====
    struct WatermarkPos {
        float x = 0.0f;
        float y = 0.0f;
    } watermarkPos;

    // ===== KEYBIND THEME =====
    struct KeybindTheme {
        ImVec4 background{ 17 / 255.0f, 20 / 255.0f, 24 / 255.0f, 0.90f };
        ImVec4 accent{ 255 / 255.0f, 125 / 255.0f, 40 / 255.0f, 1.0f };
        ImVec4 glow{ 255 / 255.0f, 125 / 255.0f, 40 / 255.0f, 0.35f };
        ImVec4 textPrimary{ 242 / 255.0f, 244 / 255.0f, 246 / 255.0f, 1.0f };
        ImVec4 textSecondary{ 138 / 255.0f, 144 / 255.0f, 153 / 255.0f, 1.0f };
        ImVec4 border{ 1.0f, 1.0f, 1.0f, 0.05f };
    } keybindTheme;

    // ===== KEYBIND POSITION =====
    struct KeybindPos {
        float x = 0.0f;
        float y = 0.0f;
    } keybindPos;

    // ===== SCREEN =====
    struct Screen {
        float width = static_cast<float>(GetSystemMetrics(SM_CXSCREEN));
        float height = static_cast<float>(GetSystemMetrics(SM_CYSCREEN));
    } screen;

    // Singleton
    static AppSettings& Get() {
        static AppSettings instance;
        return instance;
    }

    void ResetToDefault();
};

#define g_Settings AppSettings::Get()
