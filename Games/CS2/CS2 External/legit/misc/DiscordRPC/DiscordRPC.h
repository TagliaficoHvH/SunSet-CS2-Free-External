#pragma once

#include "../../../cs/settings/Settings.h"

namespace DiscordRPC {
    // Long-lived thread that maintains the IPC connection and pushes the
    // current activity once a second when enabled. No external library needed
    // (raw Windows named-pipe client).
    void Run();
}
