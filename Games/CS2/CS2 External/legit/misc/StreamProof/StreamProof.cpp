#include "StreamProof.h"

#include "../../../cs/settings/Settings.h"

#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif
#ifndef WDA_MONITOR
#define WDA_MONITOR            0x00000001
#endif
#ifndef WDA_NONE
#define WDA_NONE               0x00000000
#endif

namespace {
    bool s_lastApplied = false;
    bool s_initialized = false;
}

namespace StreamProof {

bool Apply(HWND hwnd, bool enabled) {
    if (!hwnd) return false;

    if (enabled) {
        if (SetWindowDisplayAffinity(hwnd, WDA_EXCLUDEFROMCAPTURE)) return true;
        if (SetWindowDisplayAffinity(hwnd, WDA_MONITOR))            return true;
        return false;
    }
    return SetWindowDisplayAffinity(hwnd, WDA_NONE) != 0;
}

void Tick(HWND hwnd) {
    const bool desired = g_Settings.streamProof.enabled;
    if (!s_initialized || desired != s_lastApplied) {
        Apply(hwnd, desired);
        s_lastApplied = desired;
        s_initialized = true;
    }
}

} // namespace StreamProof
