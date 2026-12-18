#pragma once
#include <string>

namespace Auth
{
    bool        Initialize();
    void        Shutdown();
    void        ReportSuspicious(const std::string& reason);
    std::string GetUsername();
    std::string GetAccessToken();
    std::string GetHwid();
    int         GetSubscriptionTimeLeft();
    std::string GetSubscriptionDisplay();
}
