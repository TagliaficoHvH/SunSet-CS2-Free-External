#include "OffsetUpdater.h"

#include <regex>
#include <fstream>
#include <sstream>
#include <ctime>
#include <filesystem>
#include "../json.hpp"
#include "offsets.h"

using json = nlohmann::json;

// ==========================================================
// Escribe una linea timestampeada en offset_debug.log
// junto al ejecutable. Funciona en Debug
// ==========================================================
#if defined(LOCAL) || defined(INFERNIUM_LOCAL)
void OffsetUpdater::Log(const std::string& msg)
{
    if (!s_logEnabled) return;

    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);

    std::wstring logPath(exePath);
    const size_t lastSlash = logPath.find_last_of(L"\\/");
    if (lastSlash != std::wstring::npos)
        logPath = logPath.substr(0, lastSlash + 1);
    logPath += L"offset_debug.log";

    std::ofstream f(logPath, std::ios::app);
    if (!f.is_open()) return;

    std::time_t t = std::time(nullptr);
    char timebuf[32] = {};
    struct tm timeinfo = {};
    localtime_s(&timeinfo, &t);
    std::strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", &timeinfo);

    f << "[" << timebuf << "] " << msg << "\n";
}
#endif


// ==========================================================
// Busca cs2-dumper.exe en varias ubicaciones:
//   1) Carpeta del ejecutable (Release via loader: %TEMP%)
//   2) Carpeta del proyecto (Debug/Release local: ..\..\)
// ==========================================================
static std::wstring GetExeDir()
{
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);

    std::wstring exeDir(exePath);
    const size_t lastSlash = exeDir.find_last_of(L"\\/");
    if (lastSlash != std::wstring::npos)
        exeDir = exeDir.substr(0, lastSlash + 1);

    return exeDir;
}

static std::wstring GetProjectDir(const std::wstring& exeDir)
{
    std::wstring projectDir = exeDir + L"..\\..\\";
    wchar_t fullProjectDir[MAX_PATH] = {};
    if (!GetFullPathNameW(projectDir.c_str(), MAX_PATH, fullProjectDir, nullptr))
        return {};

    std::wstring pd(fullProjectDir);
    if (!pd.empty() && pd.back() != L'\\' && pd.back() != L'/')
        pd += L'\\';

    return pd;
}

static std::wstring FindDumperPath(std::wstring& outDumperDir)
{
    const std::wstring exeDir = GetExeDir();
    outDumperDir = exeDir; // fallback por defecto

    // 1) Carpeta del ejecutable
    std::wstring candidate = exeDir + L"cs2-dumper.exe";
    if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES)
    {
        outDumperDir = exeDir;
        return candidate;
    }

    // 2) Carpeta del proyecto: desde x64/Debug o x64/Release, subir dos niveles
    const std::wstring projectDir = GetProjectDir(exeDir);
    if (!projectDir.empty())
    {
        candidate = projectDir + L"cs2-dumper.exe";
        if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES)
        {
            outDumperDir = projectDir;
            return candidate;
        }
    }

    // 3) Directorio de trabajo actual
    wchar_t cwd[MAX_PATH] = {};
    if (GetCurrentDirectoryW(MAX_PATH, cwd) > 0)
    {
        std::wstring cwdDir(cwd);
        if (!cwdDir.empty() && cwdDir.back() != L'\\' && cwdDir.back() != L'/')
            cwdDir += L'\\';
        candidate = cwdDir + L"cs2-dumper.exe";
        if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES)
        {
            outDumperDir = cwdDir;
            return candidate;
        }
    }

    // 4) Carpeta %APPDATA%\SunSet
    wchar_t appData[MAX_PATH] = {};
    if (GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH) > 0)
    {
        std::wstring appDir = std::wstring(appData) + L"\\SunSet\\";
        candidate = appDir + L"cs2-dumper.exe";
        if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES)
        {
            outDumperDir = appDir;
            return candidate;
        }
    }

    return {};
}

// ==========================================================
// Crea un directorio temporal unico para el dump.
// ==========================================================
static std::wstring CreateTempDumpDir(const std::wstring& baseDir)
{
    std::wstring tmpDir = baseDir + L"cs2dump_tmp_" + std::to_wstring(GetCurrentProcessId()) + L"\\";
    try
    {
        if (std::filesystem::exists(tmpDir))
            std::filesystem::remove_all(tmpDir);
        std::filesystem::create_directory(tmpDir);
    }
    catch (const std::exception& e)
    {
        (void)e;
        return {};
    }
    return tmpDir;
}

// ==========================================================
// Limpia el directorio temporal creado por el dumper.
// ==========================================================
static void CleanupDumperTempDir(const std::wstring& dir)
{
    if (dir.empty()) return;
    if (dir.find(L"cs2dump_tmp_") == std::wstring::npos) return;

    try
    {
        std::filesystem::remove_all(dir);
    }
    catch (const std::exception& e)
    {
        (void)e;
    }
}

// ==========================================================
// Ejecuta el dumper local (cs2-dumper.exe) de forma oculta.
// El dumper escribe todo en un directorio temporal; asi no
// ensuciamos la carpeta del ejecutable ni del proyecto.
// ==========================================================
static bool RunLocalDumper(std::wstring& outDumperDir)
{
    std::wstring dumperPath = FindDumperPath(outDumperDir);
    if (dumperPath.empty())
    {
        OffsetUpdater::Log("cs2-dumper.exe NO ENCONTRADO en carpeta del ejecutable ni del proyecto");
        return false;
    }

    const std::wstring baseDir = outDumperDir;
    std::wstring tmpDir = CreateTempDumpDir(baseDir);
    if (tmpDir.empty())
    {
        OffsetUpdater::Log("No se pudo crear el directorio temporal para el dumper");
        return false;
    }

    outDumperDir = tmpDir;

    {
        int len = WideCharToMultiByte(CP_UTF8, 0, dumperPath.c_str(), -1, nullptr, 0, nullptr, nullptr);
        std::string narrow;
        if (len > 0)
        {
            narrow.resize(len);
            WideCharToMultiByte(CP_UTF8, 0, dumperPath.c_str(), -1, narrow.data(), len, nullptr, nullptr);
            narrow.pop_back(); // quitar null terminator
        }
        OffsetUpdater::Log("cs2-dumper.exe encontrado: " + narrow);

        int len2 = WideCharToMultiByte(CP_UTF8, 0, tmpDir.c_str(), -1, nullptr, 0, nullptr, nullptr);
        std::string narrowTmpDir;
        if (len2 > 0)
        {
            narrowTmpDir.resize(len2);
            WideCharToMultiByte(CP_UTF8, 0, tmpDir.c_str(), -1, narrowTmpDir.data(), len2, nullptr, nullptr);
            narrowTmpDir.pop_back();
        }
        OffsetUpdater::Log("Directorio temporal de dump: " + narrowTmpDir);
    }

    // Usamos -o . y lpCurrentDirectory=tmpDir para evitar problemas con
    // comillas en la ruta del dumper (el parser de Rust no las maneja bien).
    std::wstring cmdLine = L"\"" + dumperPath + L"\" -o . -f json -n";

    STARTUPINFOW si = { sizeof(si) };
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};

    if (!CreateProcessW(
        dumperPath.c_str(),
        cmdLine.data(),
        nullptr,
        nullptr,
        FALSE,
        0,
        nullptr,
        tmpDir.c_str(),
        &si,
        &pi))
    {
        OffsetUpdater::Log("CreateProcessW para cs2-dumper.exe FALLO (error " +
            std::to_string(GetLastError()) + ")");
        return false;
    }

    // Esperamos hasta 45 segundos (el dumper puede tardar en cargar schemas)
    const DWORD waitResult = WaitForSingleObject(pi.hProcess, 45000);

    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    const bool ok = waitResult == WAIT_OBJECT_0 && exitCode == 0;
    if (!ok)
    {
        OffsetUpdater::Log("cs2-dumper.exe termino con error. waitResult=" +
            std::to_string(waitResult) + " exitCode=" + std::to_string(exitCode));
    }

    return ok;
}

// ==========================================================
// Para campos que aparecen en varias clases con el mismo nombre,
// forzamos la clase correcta. Si el dumper devuelve el campo en
// una clase distinta, lo ignoramos.
// ==========================================================
static const std::unordered_map<std::string, std::string> kPreferredClassForField = {
    // Armas / weapon services
    {"m_hActiveWeapon", "CPlayer_WeaponServices"},
    {"m_hMyWeapons", "CPlayer_WeaponServices"},
    {"m_iClip1", "C_BasePlayerWeapon"},
    {"m_bInReload", "C_CSWeaponBase"},

    // Skin / item
    {"m_AttributeManager", "C_EconEntity"},
    {"m_Item", "C_AttributeContainer"},
    {"m_iItemDefinitionIndex", "C_EconItemView"},
    {"m_AttributeList", "C_EconItemView"},
    {"m_Attributes", "CAttributeList"},
    {"m_iItemIDLow", "C_EconItemView"},
    {"m_iItemIDHigh", "C_EconItemView"},
    {"m_iAccountID", "C_EconItemView"},
    {"m_iEntityQuality", "C_EconItemView"},
    {"m_bInitialized", "C_EconItemView"},
    {"m_szCustomName", "C_EconItemView"},
    {"m_nFallbackPaintKit", "C_EconEntity"},
    {"m_flFallbackWear", "C_EconEntity"},
    {"m_nFallbackSeed", "C_EconEntity"},
    {"m_nFallbackStatTrak", "C_EconEntity"},
    {"m_OriginalOwnerXuidLow", "C_EconEntity"},
    {"m_OriginalOwnerXuidHigh", "C_EconEntity"},
    {"m_hMyWearables", "C_BaseCombatCharacter"},

    // Player pawn
    {"m_pWeaponServices", "C_BasePlayerPawn"},
    {"m_pObserverServices", "C_BasePlayerPawn"},
    {"m_pCameraServices", "C_BasePlayerPawn"},
    {"m_pItemServices", "C_BasePlayerPawn"},
    {"m_pAimPunchServices", "C_CSPlayerPawn"},
    {"m_EconGloves", "C_CSPlayerPawn"},
    {"m_bNeedToReApplyGloves", "C_CSPlayerPawn"},
    {"m_hHudModelArms", "C_CSPlayerPawn"},
    {"m_flViewmodelFOV", "C_CSPlayerPawn"},
    {"m_bIsScoped", "C_CSPlayerPawn"},
    {"m_iIDEntIndex", "C_CSPlayerPawn"},
    {"m_iShotsFired", "C_CSPlayerPawn"},
    {"m_angEyeAngles", "C_CSPlayerPawn"},
    {"m_entitySpottedState", "C_CSPlayerPawn"},

    // Controller
    {"m_pActionTrackingServices", "CCSPlayerController"},
    {"m_pInGameMoneyServices", "CCSPlayerController"},
    {"m_pInventoryServices", "CCSPlayerController"},
    {"m_hObserverPawn", "CCSPlayerController"},
    {"m_hPlayerPawn", "CCSPlayerController"},
    {"m_sSanitizedPlayerName", "CCSPlayerController"},
    {"m_iPing", "CCSPlayerController"},
    {"m_bIsLocalPlayerController", "CBasePlayerController"},
    {"m_iDesiredFOV", "CBasePlayerController"},
    {"m_hPawn", "CBasePlayerController"},

    // Services anidados
    {"m_matchStats", "CCSPlayerController_ActionTrackingServices"},
    {"m_iKills", "CSPerRoundStats_t"},
    {"m_iHeadShotKills", "CSPerRoundStats_t"},
    {"m_iAssists", "CSPerRoundStats_t"},
    {"m_iDeaths", "CSPerRoundStats_t"},
    {"m_iDamage", "CSPerRoundStats_t"},
    {"m_iUtilityDamage", "CSPerRoundStats_t"},
    {"m_iEnemiesFlashed", "CSPerRoundStats_t"},
    {"m_iObjective", "CSPerRoundStats_t"},
    {"m_iCashEarned", "CSPerRoundStats_t"},
    {"m_iLiveTime", "CSPerRoundStats_t"},
    {"m_iAccount", "CCSPlayerController_InGameMoneyServices"},
    {"m_unMusicID", "CCSPlayerController_InventoryServices"},
    {"m_bHasHelmet", "CCSPlayer_ItemServices"},
    {"m_bHasDefuser", "CCSPlayer_ItemServices"},
    {"m_iFOV", "CCSPlayerBase_CameraServices"},
    {"m_iFOVStart", "CCSPlayerBase_CameraServices"},
    {"m_hObserverTarget", "CPlayer_ObserverServices"},
    {"m_iObserverMode", "CPlayer_ObserverServices"},
    {"m_pObserverServices", "C_BasePlayerPawn"},
    {"m_bIsDefusing", "C_CSPlayerPawn"},
    {"m_bStartedArming", "C_C4"},

    // Base entity / scene node
    {"m_pGameSceneNode", "C_BaseEntity"},
    {"m_hOwnerEntity", "C_BaseEntity"},
    {"m_MoveType", "C_BaseEntity"},
    {"m_hGroundEntity", "C_BaseEntity"},
    {"m_flSimulationTime", "C_BaseEntity"},
    {"m_iHealth", "C_BaseEntity"},
    {"m_iTeamNum", "C_BaseEntity"},
    {"m_vecVelocity", "C_BaseEntity"},
    {"m_fFlags", "C_BaseEntity"},
    {"m_vecOrigin", "CGameSceneNode"},
    {"m_vecAbsOrigin", "CGameSceneNode"},
    {"m_pChild", "CGameSceneNode"},
    {"m_pNextSibling", "CGameSceneNode"},
    {"m_pOwner", "CGameSceneNode"},
    {"m_modelState", "CSkeletonInstance"},
    {"m_MeshGroupMask", "CModelState"},
    {"m_pEntity", "CEntityInstance"},
    {"m_flags", "CEntityIdentity"},
    {"m_bSpotted", "EntitySpottedState_t"},
    {"m_vecViewOffset", "C_BaseModelEntity"},
    {"m_vOldOrigin", "C_BasePlayerPawn"},
    {"v_angle", "C_BasePlayerPawn"},

    // C4 / granadas
    {"m_pGameRules", "CCSGameRulesProxy"},
    {"m_bBombPlanted", "C_CSGameRules"},
    {"m_bBombTicking", "C_CSGameRules"},
    {"m_bBombDefused", "C_CSGameRules"},
    {"m_hBombDefuser", "C_PlantedC4"},
    {"m_nBombSite", "C_PlantedC4"},
    {"m_bBeingDefused", "C_PlantedC4"},
    {"m_flC4Blow", "C_PlantedC4"},
    {"m_flDefuseLength", "C_PlantedC4"},
    {"m_flDefuseCountDown", "C_PlantedC4"},
    {"m_flThrowStrength", "C_BaseCSGrenade"},
    {"m_bDidSmokeEffect", "C_SmokeGrenadeProjectile"},
    {"m_bIsIncGrenade", "C_MolotovProjectile"},
    {"m_flFlashBangTime", "C_CSPlayerPawnBase"}
};

// ==========================================================
// Carga offsets.json, client_dll.json y buttons.json
// generados por el dumper local
// ==========================================================
static bool LoadLocalJsonOffsets(
    const std::wstring& dir,
    std::unordered_map<std::string, std::string>& out)
{
    out.clear();

    auto makePath = [&](const wchar_t* name) -> std::wstring {
        return dir + name;
    };

    // 1) offsets.json (firmas globales)
    {
        std::ifstream f(makePath(L"offsets.json"));
        if (!f.is_open()) return false;

        try
        {
            json j;
            f >> j;

            for (auto& [moduleName, values] : j.items())
            {
                if (!values.is_object()) continue;

                for (auto& [name, val] : values.items())
                {
                    if (val.is_number_integer() || val.is_number_unsigned())
                        out[name] = std::to_string(val.get<std::ptrdiff_t>());
                    else if (val.is_string())
                        out[name] = val.get<std::string>();
                }
            }
        }
        catch (const std::exception& e)
        {
            (void)e;
            return false;
        }
    }

    // 2) client_dll.json (netvars / schema fields)
    {
        std::ifstream f(makePath(L"client_dll.json"));
        if (!f.is_open()) return false;

        try
        {
            json j;
            f >> j;

            if (j.contains("client.dll") && j["client.dll"].contains("classes"))
            {
                for (auto& [className, classData] : j["client.dll"]["classes"].items())
                {
                    if (!classData.contains("fields") || !classData["fields"].is_object())
                        continue;

                    for (auto& [fieldName, offsetVal] : classData["fields"].items())
                    {
                        if (!offsetVal.is_number()) continue;

                        // Si tenemos una clase preferida para este campo, la respetamos.
                        const auto prefIt = kPreferredClassForField.find(fieldName);
                        if (prefIt != kPreferredClassForField.end() && prefIt->second != className)
                            continue;

                        out[fieldName] = std::to_string(offsetVal.get<std::ptrdiff_t>());
                    }
                }
            }
        }
        catch (const std::exception& e)
        {
            (void)e;
        }
    }

    // 3) buttons.json (dwForceJump, dwForceCrouch, etc.)
    {
        std::ifstream f(makePath(L"buttons.json"));
        if (f.is_open())
        {
            try
            {
                json j;
                f >> j;

                if (j.contains("client.dll") && j["client.dll"].is_object())
                {
                    auto& btns = j["client.dll"];
                    for (auto& [btnName, val] : btns.items())
                    {
                        if (!val.is_number()) continue;

                        std::ptrdiff_t v = val.get<std::ptrdiff_t>();
                        std::stringstream ss;
                        ss << "0x" << std::hex << v;

                        if (btnName == "jump")
                            out["dwForceJump"] = ss.str();
                        else if (btnName == "duck")
                            out["dwForceCrouch"] = ss.str();
                    }
                }
            }
            catch (const std::exception& e)
            {
                (void)e;
            }
        }
    }

    return !out.empty();
}

// ==========================================================
// Funcion principal de actualizacion de offsets
// ==========================================================
void OffsetUpdater::UpdateOffsets()
{
    // Reset de estado
    s_downloadedOk = false;
    s_loadedCount = 0;

    Log("========================================");
    Log("=== OffsetUpdater::UpdateOffsets START ===");
    Log("========================================");

    std::unordered_map<std::string, std::string> result;

    // ------------------------------------------------------------------
    // 1) Intento principal: ejecutar dumper local
    // ------------------------------------------------------------------
    std::wstring dumperDir;
    if (RunLocalDumper(dumperDir) && LoadLocalJsonOffsets(dumperDir, result))
    {
        s_downloadedOk = true;
        s_loadedCount = result.size();

        Log("Dumper local ejecutado OK");
        Log("Offsets cargados desde JSON local: " + std::to_string(s_loadedCount));

        try
        {
            offset::loadFromJson(result);
            Log("loadFromJson ejecutado sin excepciones");
        }
        catch (const std::exception& e)
        {
            Log(std::string("ERROR en loadFromJson: ") + e.what());
        }
        catch (...)
        {
            Log("ERROR desconocido en loadFromJson");
        }

        // Una vez cargados en memoria, borramos el directorio temporal
        // completo para no dejar ningun archivo suelto.
        CleanupDumperTempDir(dumperDir);

        Log("========================================");
        Log("=== FIN OK");
        Log("    Fuente   : DUMPER LOCAL");
        Log("    Offsets  : " + std::to_string(s_loadedCount) + " cargados");
        Log("========================================");

        return;
    }

    // ------------------------------------------------------------------
    // 2) El dumper no funciono.
    //    NOTA: no usamos backup local. Todo depende del dumper.
    //    Si llegamos aqui, los offsets permanecen en 0 y el cheat no
    //    funcionara correctamente. Se notifica para que los devs actuen.
    // ------------------------------------------------------------------
    Log("ERROR CRITICO: el dumper local no pudo generar los offsets.");
    Log("Los offsets no se cargaron. El cheat NO funcionara correctamente.");

    // Intentamos limpiar el directorio temporal, aunque haya fallado.
    CleanupDumperTempDir(dumperDir);

    // Aviso visible en Debug; en Release solo OutputDebugStringA.
    const char* const kFailMsg =
        "[SunSet CS2] CRITICAL: cs2-dumper.exe failed to generate offsets. "
        "The cheat will not work correctly. Contact the devs.";
    OutputDebugStringA(kFailMsg);
#if defined(_DEBUG) || defined(LOCAL) || defined(INFERNIUM_LOCAL)
    MessageBoxA(nullptr, kFailMsg, "SunSet CS2 - Offset Dump Failed", MB_OK | MB_ICONERROR);
#endif

    Log("========================================");
    Log("=== FIN FALLIDO");
    Log("========================================");
}
