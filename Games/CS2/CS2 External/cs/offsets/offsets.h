#ifndef OFFSETS_H
#define OFFSETS_H

#include <cstddef>
#include <string>
#include <unordered_map>

namespace offset {
    inline std::ptrdiff_t dwViewMatrix;
    inline std::ptrdiff_t dwLocalPlayerPawn;
    inline std::ptrdiff_t dwEntityList;
    inline std::ptrdiff_t dwLocalPlayerController;
    inline std::ptrdiff_t dwViewAngles;
    inline std::ptrdiff_t dwPlantedC4;
    inline std::ptrdiff_t dwGlobalVars;
    inline std::ptrdiff_t dwGameRules;
    inline std::ptrdiff_t dwGameEventManager;
    inline std::ptrdiff_t dwForceJump;
    inline std::ptrdiff_t dwForceCrouch;
    inline std::ptrdiff_t dwSensitivity;
    inline std::ptrdiff_t dwSensitivity_sensitivity;

    inline std::ptrdiff_t m_flFlashBangTime;
    inline std::ptrdiff_t m_bDidSmokeEffect;
	inline std::ptrdiff_t m_bIsIncGrenade;
    inline std::ptrdiff_t m_iIDEntIndex;
    inline std::ptrdiff_t m_fFlags;
    inline std::ptrdiff_t v_angle;
    inline std::ptrdiff_t m_pCameraServices;
    inline std::ptrdiff_t m_vecCsViewPunchAngle;
    inline std::ptrdiff_t m_iShotsFired;
    inline std::ptrdiff_t m_iHealth;
    inline std::ptrdiff_t m_iTeamNum;
    inline std::ptrdiff_t m_vOldOrigin;
    inline std::ptrdiff_t m_vecVelocity;
    inline std::ptrdiff_t m_hPlayerPawn;
    inline std::ptrdiff_t m_nBombSite;
    inline std::ptrdiff_t m_bBeingDefused;
    inline std::ptrdiff_t m_flC4Blow;
    inline std::ptrdiff_t m_flDefuseLength;
    inline std::ptrdiff_t m_flDefuseCountDown;
    inline std::ptrdiff_t m_bBombPlanted;
    inline std::ptrdiff_t m_pGameRules;
    inline std::ptrdiff_t m_bBombTicking;
    inline std::ptrdiff_t m_bBombDefused;
    inline std::ptrdiff_t m_hBombDefuser;

    inline std::ptrdiff_t m_pGameSceneNode;
    inline std::ptrdiff_t m_vecOrigin;
    inline std::ptrdiff_t m_vecAbsOrigin;
    inline std::ptrdiff_t m_modelState;
    inline std::ptrdiff_t m_entitySpottedState;
    inline std::ptrdiff_t m_bSpotted;
    inline std::ptrdiff_t m_angEyeAngles;

    inline std::ptrdiff_t m_sSanitizedPlayerName;
    inline std::ptrdiff_t m_pAimPunchServices;
	inline std::ptrdiff_t m_pWeaponServices;
    inline std::ptrdiff_t m_hActiveWeapon;
    inline std::ptrdiff_t m_AttributeManager;
    inline std::ptrdiff_t m_Item;
    inline std::ptrdiff_t m_iItemDefinitionIndex;
    inline std::ptrdiff_t m_pInGameMoneyServices;
    inline std::ptrdiff_t m_iAccount;
    inline std::ptrdiff_t m_pItemServices;
    inline std::ptrdiff_t m_bHasHelmet;
    inline std::ptrdiff_t m_bHasDefuser;
    inline std::ptrdiff_t m_hPawn;
    inline std::ptrdiff_t m_bIsLocalPlayerController;
    inline std::ptrdiff_t m_pInventoryServices;
    inline std::ptrdiff_t m_unMusicID;
    inline std::ptrdiff_t m_hOwnerEntity;
    inline std::ptrdiff_t m_iPing;

    inline std::ptrdiff_t m_pActionTrackingServices;
    inline std::ptrdiff_t m_matchStats;
    inline std::ptrdiff_t m_iKills;
    inline std::ptrdiff_t m_iHeadShotKills;
    inline std::ptrdiff_t m_iAssists;
    inline std::ptrdiff_t m_iDeaths;
    inline std::ptrdiff_t m_iDamage;
    inline std::ptrdiff_t m_iUtilityDamage;
    inline std::ptrdiff_t m_iEnemiesFlashed;
    inline std::ptrdiff_t m_iObjective;
    inline std::ptrdiff_t m_iCashEarned;
    inline std::ptrdiff_t m_iLiveTime;

    // ===== ViewModel =====
	inline std::ptrdiff_t m_bIsScoped;
    inline std::ptrdiff_t m_iFOV;
    inline std::ptrdiff_t m_iFOVStart;
    inline std::ptrdiff_t m_flFOVTime;
    inline std::ptrdiff_t m_flFOVRate;
    inline std::ptrdiff_t m_vecViewOffset;
    inline std::ptrdiff_t m_flViewmodelFOV;
    inline std::ptrdiff_t m_iDesiredFOV;

    // ===== Skin Changer =====
    inline std::ptrdiff_t m_iItemIDLow;
    inline std::ptrdiff_t m_iItemIDHigh;
    inline std::ptrdiff_t m_iAccountID;
    inline std::ptrdiff_t m_iEntityQuality;
    inline std::ptrdiff_t m_bInitialized;
    inline std::ptrdiff_t m_szCustomName;
    inline std::ptrdiff_t m_OriginalOwnerXuidLow;
    inline std::ptrdiff_t m_OriginalOwnerXuidHigh;
    inline std::ptrdiff_t m_nFallbackPaintKit;
    inline std::ptrdiff_t m_flFallbackWear;
    inline std::ptrdiff_t m_nFallbackSeed;
    inline std::ptrdiff_t m_nFallbackStatTrak;
    inline std::ptrdiff_t m_hMyWearables;
    inline std::ptrdiff_t m_hMyWeapons;
    inline std::ptrdiff_t m_EconGloves;
    inline std::ptrdiff_t m_bNeedToReApplyGloves;
    inline std::ptrdiff_t m_AttributeList;
    inline std::ptrdiff_t m_Attributes;
    inline std::ptrdiff_t m_hHudModelArms;
    inline std::ptrdiff_t m_pChild;
    inline std::ptrdiff_t m_pNextSibling;
    inline std::ptrdiff_t m_pOwner;
    inline std::ptrdiff_t m_pEntity;
    inline std::ptrdiff_t m_flags;
    inline std::ptrdiff_t m_MeshGroupMask;
    inline std::ptrdiff_t m_pDirtyModelData;
    inline std::ptrdiff_t m_DirtyMeshGroupMask;
    inline std::ptrdiff_t m_szCustomNameOverride;

    // ===== Grenade Prediction =====
    inline std::ptrdiff_t m_flThrowStrength;

    // ===== Backtrack =====
    inline std::ptrdiff_t m_flSimulationTime;

    // ===== BHop =====
    inline std::ptrdiff_t m_MoveType;
    inline std::ptrdiff_t m_hGroundEntity;

    // ===== Observer / Spectator =====
    inline std::ptrdiff_t m_pObserverServices;
    inline std::ptrdiff_t m_hObserverTarget;
    inline std::ptrdiff_t m_iObserverMode;
    inline std::ptrdiff_t m_hObserverPawn;

    // ===== Player Flags =====
    inline std::ptrdiff_t m_bIsDefusing;
    inline std::ptrdiff_t m_bInReload;
    inline std::ptrdiff_t m_bStartedArming;

    // ===== Weapon ammo =====
    inline std::ptrdiff_t m_iClip1;

    // ===== Sound ESP =====
    inline std::ptrdiff_t m_flEmitSoundTime;

    // funci n para inicializar desde un JSON cargado
    void loadFromJson(const std::unordered_map<std::string, std::string>& data);
}

#endif