#include "auth.h"
#include <windows.h>
#include <lmcons.h>

namespace Auth
{
    // -----------------------------------------------------------------------
    // Local offline auth stub.
    // The original server-side authentication (sunset (removed)) has been removed.
    // These functions keep the same API so callers do not need changes.
    // -----------------------------------------------------------------------
    static std::string g_Username = "Player";

    bool Initialize()
    {
        char user[UNLEN + 1] = {};
        DWORD userLen = UNLEN + 1;
        if (GetUserNameA(user, &userLen) && user[0] != '\0')
            g_Username = user;
        return true;
    }

    void Shutdown() {}

    void ReportSuspicious(const std::string&) {}

    std::string GetUsername()    { return g_Username; }
    std::string GetAccessToken() { return ""; }
    std::string GetHwid()        { return "local"; }

    int GetSubscriptionTimeLeft()
    {
        return 0x7FFFFFFF;
    }

    std::string GetSubscriptionDisplay()
    {
        return "Free";
    }
}
