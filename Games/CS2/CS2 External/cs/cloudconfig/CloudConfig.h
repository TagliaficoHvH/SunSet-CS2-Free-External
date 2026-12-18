#pragma once
#include <string>
#include <vector>

namespace CloudConfig
{
    struct Entry {
        int         id            = 0;
        std::string name;
        std::string description;
        double      price         = 0.0;
        std::string shareCode;
        std::string author;
        int         downloadCount = 0;
        std::string youtube1;
        std::string youtube2;
        std::string image1;
        std::string image2;
    };

    // Upload current config to the market. Runs synchronously — call from a detached thread.
    void Upload(const std::string& configName, const std::string& contentJson);

    // Fetch a page of public configs (20 per page). Returns false on network error.
    bool List(int page, std::vector<Entry>& outEntries, int& outTotal);

    // Download config JSON content by database id.
    std::string DownloadById(int id);

    // Download config JSON content by share code.
    std::string DownloadByShareCode(const std::string& code);

    // Set the local config directory where pending imports are saved.
    void SetConfigDirectory(const std::string& dir);

    // Start/stop background thread that calls List every 60 s and updates the cache.
    void StartAutoRefresh();
    void StopAutoRefresh();

    // Thread-safe snapshot of the last fetched list.
    std::vector<Entry> GetCachedList();

    // Check for pending market imports and save them to the config directory.
    void CheckAndApplyPending();

    enum class MutateResult { Success, Unauthorized, NotFound, OnMarket, Conflict, InvalidName, Error };
    MutateResult RenameOwned(const std::string& oldName, const std::string& newName);
    MutateResult DeleteOwned(const std::string& name);
}
