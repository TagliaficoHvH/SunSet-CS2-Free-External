#include "offsets.h"
#include <sstream>
#include <unordered_map>
#include <string>

namespace offset {
    void loadFromJson(const std::unordered_map<std::string, std::string>& data) {
        auto hexToPtrdiff = [](const std::string& str) -> std::ptrdiff_t {
            if (str.empty()) return 0;
            try {
                // Soporta strings "0x..." y numeros decimales/hexadecimales
                if (str.size() >= 2 && str[0] == '0' && (str[1] == 'x' || str[1] == 'X')) {
                    return static_cast<std::ptrdiff_t>(std::stoull(str, nullptr, 16));
                }
                return static_cast<std::ptrdiff_t>(std::stoll(str, nullptr, 0));
            }
            catch (...) {
                return 0;
            }
            };

        // Offsets globales
        if (data.count("dwViewMatrix")) dwViewMatrix = hexToPtrdiff(data.at("dwViewMatrix"));
        if (data.count("dwLocalPlayerPawn")) dwLocalPlayerPawn = hexToPtrdiff(data.at("dwLocalPlayerPawn"));
        if (data.count("dwEntityList")) dwEntityList = hexToPtrdiff(data.at("dwEntityList"));
        if (data.count("dwLocalPlayerController")) dwLocalPlayerController = hexToPtrdiff(data.at("dwLocalPlayerController"));
        if (data.count("dwViewAngles")) dwViewAngles = hexToPtrdiff(data.at("dwViewAngles"));
        if (data.count("dwPlantedC4")) dwPlantedC4 = hexToPtrdiff(data.at("dwPlantedC4"));
        if (data.count("dwGlobalVars")) dwGlobalVars = hexToPtrdiff(data.at("dwGlobalVars"));
        if (data.count("dwGameRules")) dwGameRules = hexToPtrdiff(data.at("dwGameRules"));
        if (data.count("dwGameEventManager")) dwGameEventManager = hexToPtrdiff(data.at("dwGameEventManager"));
        if (data.count("dwForceJump")) dwForceJump = hexToPtrdiff(data.at("dwForceJump"));
        if (data.count("dwForceCrouch")) dwForceCrouch = hexToPtrdiff(data.at("dwForceCrouch"));
        if (data.count("dwSensitivity")) dwSensitivity = hexToPtrdiff(data.at("dwSensitivity"));
        if (data.count("dwSensitivity_sensitivity")) dwSensitivity_sensitivity = hexToPtrdiff(data.at("dwSensitivity_sensitivity"));

        // Offsets de player
        if (data.count("m_flFlashBangTime")) m_flFlashBangTime = hexToPtrdiff(data.at("m_flFlashBangTime"));
        if (data.count("m_bDidSmokeEffect")) m_bDidSmokeEffect = hexToPtrdiff(data.at("m_bDidSmokeEffect"));
        if (data.count("m_bIsIncGrenade")) m_bIsIncGrenade = hexToPtrdiff(data.at("m_bIsIncGrenade"));
        if (data.count("m_iIDEntIndex")) m_iIDEntIndex = hexToPtrdiff(data.at("m_iIDEntIndex"));
        if (data.count("m_fFlags")) m_fFlags = hexToPtrdiff(data.at("m_fFlags"));
        if (data.count("v_angle")) v_angle = hexToPtrdiff(data.at("v_angle"));
        if (data.count("m_pCameraServices")) m_pCameraServices = hexToPtrdiff(data.at("m_pCameraServices"));
        if (data.count("m_vecCsViewPunchAngle")) m_vecCsViewPunchAngle = hexToPtrdiff(data.at("m_vecCsViewPunchAngle"));
        if (data.count("m_iShotsFired")) m_iShotsFired = hexToPtrdiff(data.at("m_iShotsFired"));
        if (data.count("m_iHealth")) m_iHealth = hexToPtrdiff(data.at("m_iHealth"));
        if (data.count("m_iTeamNum")) m_iTeamNum = hexToPtrdiff(data.at("m_iTeamNum"));
        if (data.count("m_vOldOrigin")) m_vOldOrigin = hexToPtrdiff(data.at("m_vOldOrigin"));
        if (data.count("m_vecOrigin")) m_vecOrigin = hexToPtrdiff(data.at("m_vecOrigin"));
        if (data.count("m_vecAbsOrigin")) m_vecAbsOrigin = hexToPtrdiff(data.at("m_vecAbsOrigin"));
        if (data.count("m_vecVelocity")) m_vecVelocity = hexToPtrdiff(data.at("m_vecVelocity"));
        if (data.count("m_hPlayerPawn")) m_hPlayerPawn = hexToPtrdiff(data.at("m_hPlayerPawn"));

        // Offsets de scene/model
        if (data.count("m_pGameSceneNode")) m_pGameSceneNode = hexToPtrdiff(data.at("m_pGameSceneNode"));
        if (data.count("m_modelState")) m_modelState = hexToPtrdiff(data.at("m_modelState"));
        if (data.count("m_entitySpottedState")) m_entitySpottedState = hexToPtrdiff(data.at("m_entitySpottedState"));
        if (data.count("m_bSpotted")) m_bSpotted = hexToPtrdiff(data.at("m_bSpotted"));
        if (data.count("m_angEyeAngles")) m_angEyeAngles = hexToPtrdiff(data.at("m_angEyeAngles"));

        // Offsets de items/weapons
        if (data.count("m_sSanitizedPlayerName")) m_sSanitizedPlayerName = hexToPtrdiff(data.at("m_sSanitizedPlayerName"));
        if (data.count("m_pAimPunchServices")) m_pAimPunchServices = hexToPtrdiff(data.at("m_pAimPunchServices"));
		if (data.count("m_pWeaponServices")) m_pWeaponServices = hexToPtrdiff(data.at("m_pWeaponServices"));
        if (data.count("m_hActiveWeapon")) m_hActiveWeapon = hexToPtrdiff(data.at("m_hActiveWeapon"));
        if (data.count("m_AttributeManager")) m_AttributeManager = hexToPtrdiff(data.at("m_AttributeManager"));
        if (data.count("m_Item")) m_Item = hexToPtrdiff(data.at("m_Item"));
        if (data.count("m_iItemDefinitionIndex")) m_iItemDefinitionIndex = hexToPtrdiff(data.at("m_iItemDefinitionIndex"));
        if (data.count("m_nBombSite")) m_nBombSite = hexToPtrdiff(data.at("m_nBombSite"));
        if (data.count("m_bBeingDefused")) m_bBeingDefused = hexToPtrdiff(data.at("m_bBeingDefused"));
        if (data.count("m_flC4Blow")) m_flC4Blow = hexToPtrdiff(data.at("m_flC4Blow"));
        if (data.count("m_flDefuseLength")) m_flDefuseLength = hexToPtrdiff(data.at("m_flDefuseLength"));
        if (data.count("m_flDefuseCountDown")) m_flDefuseCountDown = hexToPtrdiff(data.at("m_flDefuseCountDown"));
        if (data.count("m_bBombPlanted")) m_bBombPlanted = hexToPtrdiff(data.at("m_bBombPlanted"));
        if (data.count("m_pGameRules")) m_pGameRules = hexToPtrdiff(data.at("m_pGameRules"));
        if (data.count("m_bBombTicking")) m_bBombTicking = hexToPtrdiff(data.at("m_bBombTicking"));
        if (data.count("m_bBombDefused")) m_bBombDefused = hexToPtrdiff(data.at("m_bBombDefused"));
        if (data.count("m_hBombDefuser")) m_hBombDefuser = hexToPtrdiff(data.at("m_hBombDefuser"));

        // Offsets de servicios
        if (data.count("m_pInGameMoneyServices")) m_pInGameMoneyServices = hexToPtrdiff(data.at("m_pInGameMoneyServices"));
        if (data.count("m_iAccount")) m_iAccount = hexToPtrdiff(data.at("m_iAccount"));
        if (data.count("m_pItemServices")) m_pItemServices = hexToPtrdiff(data.at("m_pItemServices"));
        if (data.count("m_bHasHelmet")) m_bHasHelmet = hexToPtrdiff(data.at("m_bHasHelmet"));
        if (data.count("m_bHasDefuser")) m_bHasDefuser = hexToPtrdiff(data.at("m_bHasDefuser"));

        // Offsets de controller
        if (data.count("m_hPawn")) m_hPawn = hexToPtrdiff(data.at("m_hPawn"));
        if (data.count("m_bIsLocalPlayerController")) m_bIsLocalPlayerController = hexToPtrdiff(data.at("m_bIsLocalPlayerController"));
        if (data.count("m_pInventoryServices")) m_pInventoryServices = hexToPtrdiff(data.at("m_pInventoryServices"));
        if (data.count("m_unMusicID")) m_unMusicID = hexToPtrdiff(data.at("m_unMusicID"));
        if (data.count("m_iPing")) m_iPing = hexToPtrdiff(data.at("m_iPing"));
        if (data.count("m_hOwnerEntity")) m_hOwnerEntity = hexToPtrdiff(data.at("m_hOwnerEntity"));
        if (data.count("m_flThrowStrength")) m_flThrowStrength = hexToPtrdiff(data.at("m_flThrowStrength"));

        // Offsets de estadísticas
        if (data.count("m_pActionTrackingServices")) m_pActionTrackingServices = hexToPtrdiff(data.at("m_pActionTrackingServices"));
        if (data.count("m_matchStats")) m_matchStats = hexToPtrdiff(data.at("m_matchStats"));
        if (data.count("m_iKills")) m_iKills = hexToPtrdiff(data.at("m_iKills"));
        if (data.count("m_iHeadShotKills")) m_iHeadShotKills = hexToPtrdiff(data.at("m_iHeadShotKills"));
        if (data.count("m_iAssists")) m_iAssists = hexToPtrdiff(data.at("m_iAssists"));
        if (data.count("m_iDeaths")) m_iDeaths = hexToPtrdiff(data.at("m_iDeaths"));
        if (data.count("m_iDamage")) m_iDamage = hexToPtrdiff(data.at("m_iDamage"));
        if (data.count("m_iUtilityDamage")) m_iUtilityDamage = hexToPtrdiff(data.at("m_iUtilityDamage"));
        if (data.count("m_iEnemiesFlashed")) m_iEnemiesFlashed = hexToPtrdiff(data.at("m_iEnemiesFlashed"));
        if (data.count("m_iObjective")) m_iObjective = hexToPtrdiff(data.at("m_iObjective"));
        if (data.count("m_iCashEarned")) m_iCashEarned = hexToPtrdiff(data.at("m_iCashEarned"));
        if (data.count("m_iLiveTime")) m_iLiveTime = hexToPtrdiff(data.at("m_iLiveTime"));

        // ViewModel
		if (data.count("m_bIsScoped")) m_bIsScoped = hexToPtrdiff(data.at("m_bIsScoped"));
        if (data.count("m_iFOV")) m_iFOV = hexToPtrdiff(data.at("m_iFOV"));
        if (data.count("m_iFOVStart")) m_iFOVStart = hexToPtrdiff(data.at("m_iFOVStart"));
        if (data.count("m_flFOVTime")) m_flFOVTime = hexToPtrdiff(data.at("m_flFOVTime"));
        if (data.count("m_flFOVRate")) m_flFOVRate = hexToPtrdiff(data.at("m_flFOVRate"));
        if (data.count("m_vecViewOffset")) m_vecViewOffset = hexToPtrdiff(data.at("m_vecViewOffset"));
        if (data.count("m_flViewmodelFOV")) m_flViewmodelFOV = hexToPtrdiff(data.at("m_flViewmodelFOV"));
        if (data.count("m_iDesiredFOV")) m_iDesiredFOV = hexToPtrdiff(data.at("m_iDesiredFOV"));

        // Skin Changer
        if (data.count("m_iItemIDLow")) m_iItemIDLow = hexToPtrdiff(data.at("m_iItemIDLow"));
        if (data.count("m_iItemIDHigh")) m_iItemIDHigh = hexToPtrdiff(data.at("m_iItemIDHigh"));
        if (data.count("m_iAccountID")) m_iAccountID = hexToPtrdiff(data.at("m_iAccountID"));
        if (data.count("m_iEntityQuality")) m_iEntityQuality = hexToPtrdiff(data.at("m_iEntityQuality"));
        if (data.count("m_bInitialized")) m_bInitialized = hexToPtrdiff(data.at("m_bInitialized"));
        if (data.count("m_szCustomName")) m_szCustomName = hexToPtrdiff(data.at("m_szCustomName"));
        if (data.count("m_OriginalOwnerXuidLow")) m_OriginalOwnerXuidLow = hexToPtrdiff(data.at("m_OriginalOwnerXuidLow"));
        if (data.count("m_OriginalOwnerXuidHigh")) m_OriginalOwnerXuidHigh = hexToPtrdiff(data.at("m_OriginalOwnerXuidHigh"));
        if (data.count("m_nFallbackPaintKit")) m_nFallbackPaintKit = hexToPtrdiff(data.at("m_nFallbackPaintKit"));
        if (data.count("m_flFallbackWear")) m_flFallbackWear = hexToPtrdiff(data.at("m_flFallbackWear"));
        if (data.count("m_nFallbackSeed")) m_nFallbackSeed = hexToPtrdiff(data.at("m_nFallbackSeed"));
        if (data.count("m_nFallbackStatTrak")) m_nFallbackStatTrak = hexToPtrdiff(data.at("m_nFallbackStatTrak"));
        if (data.count("m_hMyWearables")) m_hMyWearables = hexToPtrdiff(data.at("m_hMyWearables"));
        if (data.count("m_hMyWeapons")) m_hMyWeapons = hexToPtrdiff(data.at("m_hMyWeapons"));
        if (data.count("m_EconGloves")) m_EconGloves = hexToPtrdiff(data.at("m_EconGloves"));
        if (data.count("m_bNeedToReApplyGloves")) m_bNeedToReApplyGloves = hexToPtrdiff(data.at("m_bNeedToReApplyGloves"));
        if (data.count("m_AttributeList")) m_AttributeList = hexToPtrdiff(data.at("m_AttributeList"));
        if (data.count("m_Attributes")) m_Attributes = hexToPtrdiff(data.at("m_Attributes"));
        if (data.count("m_hHudModelArms")) m_hHudModelArms = hexToPtrdiff(data.at("m_hHudModelArms"));
        if (data.count("m_pChild")) m_pChild = hexToPtrdiff(data.at("m_pChild"));
        if (data.count("m_pNextSibling")) m_pNextSibling = hexToPtrdiff(data.at("m_pNextSibling"));
        if (data.count("m_pOwner")) m_pOwner = hexToPtrdiff(data.at("m_pOwner"));
        if (data.count("m_pEntity")) m_pEntity = hexToPtrdiff(data.at("m_pEntity"));
        if (data.count("m_flags")) m_flags = hexToPtrdiff(data.at("m_flags"));
        if (data.count("m_MeshGroupMask")) m_MeshGroupMask = hexToPtrdiff(data.at("m_MeshGroupMask"));
        if (data.count("m_pDirtyModelData")) m_pDirtyModelData = hexToPtrdiff(data.at("m_pDirtyModelData"));
        if (data.count("m_DirtyMeshGroupMask")) m_DirtyMeshGroupMask = hexToPtrdiff(data.at("m_DirtyMeshGroupMask"));
        if (data.count("m_szCustomNameOverride")) m_szCustomNameOverride = hexToPtrdiff(data.at("m_szCustomNameOverride"));
        if (data.count("m_MoveType")) m_MoveType = hexToPtrdiff(data.at("m_MoveType"));
        if (data.count("m_hGroundEntity")) m_hGroundEntity = hexToPtrdiff(data.at("m_hGroundEntity"));
        if (data.count("m_flSimulationTime")) m_flSimulationTime = hexToPtrdiff(data.at("m_flSimulationTime"));

        // Observer / Spectator
        if (data.count("m_pObserverServices")) m_pObserverServices = hexToPtrdiff(data.at("m_pObserverServices"));
        if (data.count("m_hObserverTarget")) m_hObserverTarget = hexToPtrdiff(data.at("m_hObserverTarget"));
        if (data.count("m_iObserverMode")) m_iObserverMode = hexToPtrdiff(data.at("m_iObserverMode"));
        if (data.count("m_hObserverPawn")) m_hObserverPawn = hexToPtrdiff(data.at("m_hObserverPawn"));
        if (data.count("m_bIsDefusing")) m_bIsDefusing = hexToPtrdiff(data.at("m_bIsDefusing"));
        if (data.count("m_bInReload")) m_bInReload = hexToPtrdiff(data.at("m_bInReload"));
        if (data.count("m_bStartedArming")) m_bStartedArming = hexToPtrdiff(data.at("m_bStartedArming"));
        if (data.count("m_iClip1")) m_iClip1 = hexToPtrdiff(data.at("m_iClip1"));
        if (data.count("m_flEmitSoundTime")) m_flEmitSoundTime = hexToPtrdiff(data.at("m_flEmitSoundTime"));

        // Nota: ya NO aplicamos fallbacks hardcodeados. Si un offset no se
        // cargo, permanece en 0. El objetivo es detectar rapidamente cuando
        // el dumper o el backup local estan desactualizados.
    }
}