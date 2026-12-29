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
#endif

    inline static bool   s_downloadedOk = false;
    inline static size_t s_loadedCount = 0;
};