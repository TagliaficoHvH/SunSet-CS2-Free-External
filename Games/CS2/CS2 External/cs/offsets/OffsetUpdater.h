#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <string>
#include <unordered_map>

class OffsetUpdater
{
public:
    static void UpdateOffsets();

    static bool   WasDownloaded() { return s_downloadedOk; }
    static size_t LoadedOffsetCount() { return s_loadedCount; }

    // Logging publico para que helpers externos puedan reportar errores.
    // En Release es no-op; en Debug/Local escribe a offset_debug.log.
#if defined(LOCAL) || defined(INFERNIUM_LOCAL)
    static void Log(const std::string& msg);
    static void EnableLogging(bool enable) { s_logEnabled = enable; }
#else
    static void Log(const std::string&) {}  // inline no-op en Release
    static void EnableLogging(bool) {}      // no-op en Release
#endif

private:
#if defined(LOCAL) || defined(INFERNIUM_LOCAL)
    inline static bool s_logEnabled = true;

    // En Debug/Local usamos el servidor publico sin autenticacion
    static constexpr const wchar_t* HOST = L"raw.githubusercontent.com";
    static constexpr const wchar_t* PATH_CLIENT_DLL = L"/a2x/cs2-dumper/main/output/client_dll.cs";
    static constexpr const wchar_t* PATH_OFFSETS = L"/a2x/cs2-dumper/main/output/offsets.cs";
    static constexpr const wchar_t* HOST_ALT = L"cs2-offsets-server.onrender.com";
    static constexpr const wchar_t* PATH_CLIENT_DLL_ALT = L"/client_dll";
    static constexpr const wchar_t* PATH_OFFSETS_ALT = L"/offsets";
#else
    // Build Release: la descarga remota esta desactivada; los offsets
    // se generan siempre con cs2-dumper.exe local.
#endif

    inline static bool   s_downloadedOk = false;
    inline static size_t s_loadedCount = 0;
};