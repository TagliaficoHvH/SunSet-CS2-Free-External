#pragma once

#include <Windows.h>

namespace StreamProof {
    // Apply WDA_EXCLUDEFROMCAPTURE (Windows 10 2004+) or WDA_MONITOR fallback.
    // Returns true if the affinity was applied successfully.
    bool Apply(HWND hwnd, bool enabled);

    // Called every frame so toggling the setting takes effect live.
    void Tick(HWND hwnd);
}
