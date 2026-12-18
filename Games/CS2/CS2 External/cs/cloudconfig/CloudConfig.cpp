#include "CloudConfig.h"

namespace CloudConfig
{
    // -----------------------------------------------------------------------
    // Local open-source build: the config market/cloud sync has been removed.
    // All functions are stubs so callers keep compiling and behaving safely.
    // -----------------------------------------------------------------------

    void Upload(const std::string&, const std::string&) {}

    bool List(int, std::vector<Entry>& outEntries, int& outTotal)
    {
        outEntries.clear();
        outTotal = 0;
        return false;
    }

    std::string DownloadById(int) { return ""; }

    std::string DownloadByShareCode(const std::string&) { return ""; }

    void SetConfigDirectory(const std::string& dir)
    {
        (void)dir;
    }

    void CheckAndApplyPending() {}

    void StartAutoRefresh() {}

    void StopAutoRefresh() {}

    std::vector<Entry> GetCachedList()
    {
        return {};
    }

    MutateResult RenameOwned(const std::string&, const std::string&)
    {
        return MutateResult::Error;
    }

    MutateResult DeleteOwned(const std::string&)
    {
        return MutateResult::Error;
    }
}
