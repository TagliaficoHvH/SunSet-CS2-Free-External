#define NOMINMAX
#include "SpotifyService.h"
#include <Windows.h>
#include <winhttp.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>
#include "../../cs/json.hpp"
#include "../../cs/stb_image.h"
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <string>
#include <vector>
#include <sstream>
#include <algorithm>
#include <cctype>

#pragma comment(lib, "windowsapp.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "user32.lib")

using namespace winrt;
using namespace Windows::Media::Control;
using namespace Windows::Storage::Streams;

namespace SpotifyService {
namespace {
    std::atomic<bool> s_running{false};
    std::thread s_workerThread;
    std::mutex s_stateMutex;
    SpotifyTrackState s_currentState;

    std::string s_lastTrackKey;

    // Dedicated seek background dispatcher with request coalescing
    std::thread s_seekThread;
    std::mutex s_seekMutex;
    std::condition_variable s_seekCv;
    float s_pendingSeekSec = -1.0f;

    struct HttpHandle {
        HINTERNET handle = nullptr;
        ~HttpHandle() {
            if (handle)
                WinHttpCloseHandle(handle);
        }
    };

    std::string UrlEncode(const std::string& value)
    {
        std::ostringstream escaped;
        escaped.fill('0');
        escaped << std::hex;
        for (char c : value)
        {
            if (std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.' || c == '~')
            {
                escaped << c;
            }
            else if (c == ' ')
            {
                escaped << "+";
            }
            else
            {
                escaped << '%' << std::setw(2) << std::uppercase
                        << static_cast<int>(static_cast<unsigned char>(c));
            }
        }
        return escaped.str();
    }

    std::vector<uint8_t> HttpGet(const std::wstring& host, const std::wstring& path)
    {
        std::vector<uint8_t> bytes;
        HttpHandle session{WinHttpOpen(L"SunSetSpotify/1.0", WINHTTP_ACCESS_TYPE_NO_PROXY,
                                       WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
        if (!session.handle)
            return bytes;

        WinHttpSetTimeouts(session.handle, 4000, 4000, 4000, 4000);

        HttpHandle connection{WinHttpConnect(session.handle, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0)};
        if (!connection.handle)
            return bytes;

        HttpHandle request{WinHttpOpenRequest(connection.handle, L"GET", path.c_str(), nullptr,
                                              WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                              WINHTTP_FLAG_SECURE)};
        if (!request.handle)
            return bytes;

        if (!WinHttpSendRequest(request.handle, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                WINHTTP_NO_REQUEST_DATA, 0, 0, 0))
            return bytes;

        if (!WinHttpReceiveResponse(request.handle, nullptr))
            return bytes;

        DWORD statusCode = 0;
        DWORD statusSize = sizeof(statusCode);
        if (!WinHttpQueryHeaders(request.handle, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                 WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX) ||
            statusCode != 200)
        {
            return bytes;
        }

        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(6);
        while (std::chrono::steady_clock::now() < deadline)
        {
            DWORD available = 0;
            if (!WinHttpQueryDataAvailable(request.handle, &available) || available == 0)
                break;

            if (bytes.size() + available > 10 * 1024 * 1024)
                return {};

            const size_t offset = bytes.size();
            bytes.resize(offset + available);
            DWORD read = 0;
            if (!WinHttpReadData(request.handle, bytes.data() + offset, available, &read) || read == 0)
            {
                bytes.resize(offset);
                break;
            }
            bytes.resize(offset + read);
        }

        return bytes;
    }

    std::vector<LyricLine> ParseSyncedLyrics(const std::string& lrcText)
    {
        std::vector<LyricLine> result;
        std::istringstream stream(lrcText);
        std::string rawLine;

        while (std::getline(stream, rawLine))
        {
            if (rawLine.empty())
                continue;

            // An LRC line can contain multiple tags: e.g. [00:12.34][00:45.67] Chorus
            size_t pos = 0;
            std::vector<float> timestamps;

            while (pos < rawLine.length() && rawLine[pos] == '[')
            {
                size_t close = rawLine.find(']', pos);
                if (close == std::string::npos)
                    break;

                std::string tag = rawLine.substr(pos + 1, close - pos - 1);
                size_t colon = tag.find(':');
                if (colon != std::string::npos)
                {
                    try
                    {
                        float min = std::stof(tag.substr(0, colon));
                        float sec = std::stof(tag.substr(colon + 1));
                        timestamps.push_back(min * 60.0f + sec);
                    }
                    catch (...) {}
                }
                pos = close + 1;
            }

            std::string text = (pos < rawLine.length()) ? rawLine.substr(pos) : "";
            // Trim leading and trailing spaces
            while (!text.empty() && (text.front() == ' ' || text.front() == '\t'))
                text.erase(text.begin());
            while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r'))
                text.pop_back();

            for (float t : timestamps)
            {
                result.push_back({t, text});
            }
        }

        std::sort(result.begin(), result.end(), [](const LyricLine& a, const LyricLine& b) {
            return a.time_sec < b.time_sec;
        });

        return result;
    }

    std::vector<LyricLine> FetchLyrics(const std::string& artist, const std::string& title, float durationSec)
    {
        std::vector<LyricLine> lyrics;
        if (artist.empty() && title.empty())
            return lyrics;

        // Try exact match endpoint: /api/get?artist_name=...&track_name=...
        std::string pathStr = "/api/get?artist_name=" + UrlEncode(artist) + "&track_name=" + UrlEncode(title);
        std::wstring wpath(pathStr.begin(), pathStr.end());
        auto rawJson = HttpGet(L"lrclib.net", wpath);

        if (rawJson.empty())
        {
            // Fallback search endpoint: /api/search?q=...
            std::string searchPath = "/api/search?q=" + UrlEncode(artist + " " + title);
            std::wstring wsearchPath(searchPath.begin(), searchPath.end());
            rawJson = HttpGet(L"lrclib.net", wsearchPath);

            if (!rawJson.empty())
            {
                try
                {
                    std::string jsonStr(rawJson.begin(), rawJson.end());
                    auto j = nlohmann::json::parse(jsonStr);
                    if (j.is_array() && !j.empty())
                    {
                        auto first = j.front();
                        if (first.contains("syncedLyrics") && !first["syncedLyrics"].is_null())
                        {
                            std::string synced = first["syncedLyrics"].get<std::string>();
                            lyrics = ParseSyncedLyrics(synced);
                        }
                        else if (first.contains("plainLyrics") && !first["plainLyrics"].is_null())
                        {
                            std::string plain = first["plainLyrics"].get<std::string>();
                            std::istringstream stream(plain);
                            std::string line;
                            std::vector<std::string> lines;
                            while (std::getline(stream, line))
                            {
                                if (!line.empty())
                                    lines.push_back(line);
                            }
                            if (!lines.empty() && durationSec > 0.0f)
                            {
                                float step = durationSec / static_cast<float>(lines.size());
                                for (size_t i = 0; i < lines.size(); ++i)
                                    lyrics.push_back({static_cast<float>(i) * step, lines[i]});
                            }
                        }
                    }
                }
                catch (...) {}
            }
        }
        else
        {
            try
            {
                std::string jsonStr(rawJson.begin(), rawJson.end());
                auto j = nlohmann::json::parse(jsonStr);
                if (j.contains("syncedLyrics") && !j["syncedLyrics"].is_null())
                {
                    std::string synced = j["syncedLyrics"].get<std::string>();
                    lyrics = ParseSyncedLyrics(synced);
                }
                else if (j.contains("plainLyrics") && !j["plainLyrics"].is_null())
                {
                    std::string plain = j["plainLyrics"].get<std::string>();
                    std::istringstream stream(plain);
                    std::string line;
                    std::vector<std::string> lines;
                    while (std::getline(stream, line))
                    {
                        if (!line.empty())
                            lines.push_back(line);
                    }
                    if (!lines.empty() && durationSec > 0.0f)
                    {
                        float step = durationSec / static_cast<float>(lines.size());
                        for (size_t i = 0; i < lines.size(); ++i)
                            lyrics.push_back({static_cast<float>(i) * step, lines[i]});
                    }
                }
            }
            catch (...) {}
        }

        return lyrics;
    }

    bool FetchArtworkFromITunes(const std::string& artist, const std::string& title,
                                DecodedImageBuffer& outImage)
    {
        std::string query = "/search?term=" + UrlEncode(artist + " " + title) + "&entity=song&limit=1";
        std::wstring wquery(query.begin(), query.end());
        auto response = HttpGet(L"itunes.apple.com", wquery);
        if (response.empty())
            return false;

        try
        {
            std::string jsonStr(response.begin(), response.end());
            auto j = nlohmann::json::parse(jsonStr);
            if (j.contains("results") && j["results"].is_array() && !j["results"].empty())
            {
                auto first = j["results"].front();
                if (first.contains("artworkUrl100"))
                {
                    std::string artUrl = first["artworkUrl100"].get<std::string>();
                    size_t pos = artUrl.rfind("100x100bb.jpg");
                    if (pos != std::string::npos)
                        artUrl.replace(pos, 13, "600x600bb.jpg");

                    if (artUrl.find("https://") == 0)
                    {
                        size_t slash = artUrl.find('/', 8);
                        if (slash != std::string::npos)
                        {
                            std::string host = artUrl.substr(8, slash - 8);
                            std::string path = artUrl.substr(slash);
                            std::wstring whost(host.begin(), host.end());
                            std::wstring wpath(path.begin(), path.end());
                            auto imgBytes = HttpGet(whost, wpath);
                            if (!imgBytes.empty())
                            {
                                int w = 0, h = 0, channels = 0;
                                unsigned char* pixels = stbi_load_from_memory(
                                    imgBytes.data(), static_cast<int>(imgBytes.size()),
                                    &w, &h, &channels, 4);
                                if (pixels)
                                {
                                    outImage.width = w;
                                    outImage.height = h;
                                    outImage.rgba.assign(pixels, pixels + (w * h * 4));
                                    stbi_image_free(pixels);
                                    return true;
                                }
                            }
                        }
                    }
                }
            }
        }
        catch (...) {}

        return false;
    }

    HWND FindSpotifyWindow()
    {
        HWND result = nullptr;
        EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
            if (!IsWindowVisible(hwnd))
                return TRUE;
            DWORD pid = 0;
            GetWindowThreadProcessId(hwnd, &pid);
            HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
            if (hProcess)
            {
                char name[MAX_PATH]{};
                DWORD size = MAX_PATH;
                if (QueryFullProcessImageNameA(hProcess, 0, name, &size))
                {
                    std::string procName(name);
                    std::transform(procName.begin(), procName.end(), procName.begin(), ::tolower);
                    if (procName.find("spotify.exe") != std::string::npos)
                    {
                        char className[128]{};
                        GetClassNameA(hwnd, className, sizeof(className));
                        if (std::strcmp(className, "Chrome_WidgetWin_0") == 0)
                        {
                            *reinterpret_cast<HWND*>(lParam) = hwnd;
                            CloseHandle(hProcess);
                            return FALSE; // Found!
                        }
                    }
                }
                CloseHandle(hProcess);
            }
            return TRUE;
        }, reinterpret_cast<LPARAM>(&result));
        return result;
    }

    void DispatchMediaControl(int action)
    {
        // action: 0 = PlayPause, 1 = Next, 2 = Prev
        std::thread([action]() {
            try
            {
                winrt::init_apartment(winrt::apartment_type::multi_threaded);
            }
            catch (...) {}

            bool handled = false;

            // 1. Direct command via Windows GSMTC
            try
            {
                auto manager = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
                if (manager)
                {
                    auto sessions = manager.GetSessions();
                    for (uint32_t i = 0; i < sessions.Size(); ++i)
                    {
                        auto s = sessions.GetAt(i);
                        std::string appId = winrt::to_string(s.SourceAppUserModelId());
                        std::transform(appId.begin(), appId.end(), appId.begin(), ::tolower);
                        if (appId.find("spotify") != std::string::npos)
                        {
                            if (action == 0) handled = s.TryTogglePlayPauseAsync().get();
                            else if (action == 1) handled = s.TrySkipNextAsync().get();
                            else if (action == 2) handled = s.TrySkipPreviousAsync().get();
                            if (handled)
                                break;
                        }
                    }

                    if (!handled)
                    {
                        auto curr = manager.GetCurrentSession();
                        if (curr)
                        {
                            if (action == 0) handled = curr.TryTogglePlayPauseAsync().get();
                            else if (action == 1) handled = curr.TrySkipNextAsync().get();
                            else if (action == 2) handled = curr.TrySkipPreviousAsync().get();
                        }
                    }
                }
            }
            catch (...) {}

            if (handled)
                return;

            // 2. Fallback: SendInput keyboard media keys with extended key flags
            WORD vk = 0;
            if (action == 0) vk = VK_MEDIA_PLAY_PAUSE;
            else if (action == 1) vk = VK_MEDIA_NEXT_TRACK;
            else if (action == 2) vk = VK_MEDIA_PREV_TRACK;

            INPUT inputs[2]{};
            inputs[0].type = INPUT_KEYBOARD;
            inputs[0].ki.wVk = vk;
            inputs[0].ki.wScan = static_cast<WORD>(MapVirtualKeyA(vk, MAPVK_VK_TO_VSC));
            inputs[0].ki.dwFlags = KEYEVENTF_EXTENDEDKEY;

            inputs[1].type = INPUT_KEYBOARD;
            inputs[1].ki.wVk = vk;
            inputs[1].ki.wScan = inputs[0].ki.wScan;
            inputs[1].ki.dwFlags = KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP;

            SendInput(2, inputs, sizeof(INPUT));
        }).detach();
    }

    void WorkerLoop()
    {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);

        GlobalSystemMediaTransportControlsSessionManager manager{nullptr};
        try
        {
            manager = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
        }
        catch (...) {}

        // Anchor for monotonic continuous playback clock
        float anchorPosition = 0.0f;
        auto anchorTime = std::chrono::steady_clock::now();
        float lastReportedPosition = -1.0f;
        bool wasPlaying = false;

        while (s_running.load())
        {
            bool foundMedia = false;
            std::string curTitle;
            std::string curArtist;
            std::string curAlbum;
            float reportedPos = 0.0f;
            float reportedDur = 0.0f;
            bool isPlaying = false;
            std::vector<uint8_t> thumbnailBytes;

            // 1. Check GSMTC session
            if (manager)
            {
                try
                {
                    GlobalSystemMediaTransportControlsSession targetSession{nullptr};
                    auto sessions = manager.GetSessions();

                    for (uint32_t i = 0; i < sessions.Size(); ++i)
                    {
                        auto session = sessions.GetAt(i);
                        std::string appIdLower = winrt::to_string(session.SourceAppUserModelId());
                        std::transform(appIdLower.begin(), appIdLower.end(), appIdLower.begin(), ::tolower);
                        if (appIdLower.find("spotify") != std::string::npos)
                        {
                            targetSession = session;
                            break;
                        }
                    }

                    if (!targetSession)
                    {
                        targetSession = manager.GetCurrentSession();
                    }

                    if (targetSession)
                    {
                        auto playback = targetSession.GetPlaybackInfo();
                        if (playback)
                        {
                            isPlaying = (playback.PlaybackStatus() ==
                                         GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing);
                        }

                        auto timeline = targetSession.GetTimelineProperties();
                        if (timeline)
                        {
                            reportedPos = static_cast<float>(timeline.Position().count()) / 10000000.0f;
                            reportedDur = static_cast<float>(timeline.EndTime().count()) / 10000000.0f;
                        }

                        auto mediaProps = targetSession.TryGetMediaPropertiesAsync().get();
                        if (mediaProps)
                        {
                            curTitle = winrt::to_string(mediaProps.Title());
                            curArtist = winrt::to_string(mediaProps.Artist());
                            curAlbum = winrt::to_string(mediaProps.AlbumTitle());

                            if (!curTitle.empty() || !curArtist.empty())
                                foundMedia = true;

                            auto thumbRef = mediaProps.Thumbnail();
                            if (thumbRef)
                            {
                                try
                                {
                                    auto stream = thumbRef.OpenReadAsync().get();
                                    if (stream)
                                    {
                                        auto streamSize = static_cast<uint32_t>(stream.Size());
                                        if (streamSize > 0 && streamSize < 10 * 1024 * 1024)
                                        {
                                            Buffer buffer(streamSize);
                                            stream.ReadAsync(buffer, streamSize, InputStreamOptions::None).get();
                                            thumbnailBytes.assign(buffer.data(), buffer.data() + buffer.Length());
                                        }
                                    }
                                }
                                catch (...) {}
                            }
                        }
                    }
                }
                catch (...) {}
            }

            // 2. Fallback: Spotify Window Title if GSMTC has no session
            if (!foundMedia)
            {
                HWND spotifyHwnd = FindSpotifyWindow();
                if (spotifyHwnd)
                {
                    char titleBuf[512]{};
                    GetWindowTextA(spotifyHwnd, titleBuf, sizeof(titleBuf));
                    std::string wTitle(titleBuf);

                    if (!wTitle.empty() &&
                        wTitle != "Spotify" &&
                        wTitle != "Spotify Free" &&
                        wTitle != "Spotify Premium" &&
                        wTitle != "Default IME")
                    {
                        size_t dash = wTitle.find(" - ");
                        if (dash != std::string::npos)
                        {
                            foundMedia = true;
                            curArtist = wTitle.substr(0, dash);
                            curTitle = wTitle.substr(dash + 3);
                            curAlbum = "Spotify";
                            isPlaying = true;
                        }
                    }
                }
            }

            if (foundMedia)
            {
                auto now = std::chrono::steady_clock::now();

                // Monotonic position tracking:
                // If Spotify updated its Position property by more than 1.5 seconds (seek or new track),
                // or if playback state flipped (play/pause):
                if (std::abs(reportedPos - lastReportedPosition) > 1.2f || (isPlaying != wasPlaying))
                {
                    anchorPosition = reportedPos;
                    anchorTime = now;
                    lastReportedPosition = reportedPos;
                    wasPlaying = isPlaying;
                }

                // Compute exact smooth continuous current position
                float curLivePos = anchorPosition;
                if (isPlaying)
                {
                    float elapsed = std::chrono::duration<float>(now - anchorTime).count();
                    curLivePos += elapsed;
                    if (reportedDur > 0.0f && curLivePos > reportedDur)
                        curLivePos = reportedDur;
                }

                std::string trackKey = curArtist + " - " + curTitle;
                bool trackChanged = (trackKey != s_lastTrackKey);

                if (trackChanged)
                {
                    s_lastTrackKey = trackKey;

                    // Asynchronously fetch lyrics and artwork in a dedicated thread
                    // so the playback timeline tracking NEVER pauses!
                    std::thread([curArtist, curTitle, reportedDur, thumbnailBytes]() {
                        // 1. Synced lyrics
                        auto fetchedLyrics = FetchLyrics(curArtist, curTitle, reportedDur);

                        // 2. Artwork
                        DecodedImageBuffer fetchedImg;
                        bool hasImg = false;
                        if (!thumbnailBytes.empty())
                        {
                            int w = 0, h = 0, channels = 0;
                            unsigned char* pixels = stbi_load_from_memory(
                                thumbnailBytes.data(), static_cast<int>(thumbnailBytes.size()),
                                &w, &h, &channels, 4);
                            if (pixels)
                            {
                                fetchedImg.width = w;
                                fetchedImg.height = h;
                                fetchedImg.rgba.assign(pixels, pixels + (w * h * 4));
                                stbi_image_free(pixels);
                                hasImg = true;
                            }
                        }
                        if (!hasImg)
                        {
                            hasImg = FetchArtworkFromITunes(curArtist, curTitle, fetchedImg);
                        }

                        // Safely commit new lyrics and image to current state
                        std::lock_guard<std::mutex> lock(s_stateMutex);
                        s_currentState.lyrics = std::move(fetchedLyrics);
                        s_currentState.lyrics_loaded = true;

                        if (hasImg)
                        {
                            s_currentState.image_buffer = std::move(fetchedImg);
                            s_currentState.new_image_available = true;
                        }
                    }).detach();
                }

                // Atomically update state
                {
                    std::lock_guard<std::mutex> lock(s_stateMutex);
                    s_currentState.has_media = true;
                    s_currentState.is_playing = isPlaying;
                    s_currentState.title = curTitle;
                    s_currentState.artist = curArtist;
                    s_currentState.album = curAlbum;
                    s_currentState.position_sec = curLivePos;
                    s_currentState.duration_sec = reportedDur;
                    s_currentState.last_sync_time = now;
                }
            }
            else
            {
                std::lock_guard<std::mutex> lock(s_stateMutex);
                s_currentState.has_media = false;
                s_currentState.is_playing = false;
            }

            // High frequency, low latency loop (80ms)
            std::this_thread::sleep_for(std::chrono::milliseconds(80));
        }
    }

    void SeekWorkerLoop()
    {
        try
        {
            winrt::init_apartment(winrt::apartment_type::multi_threaded);
        }
        catch (...) {}

        while (s_running.load())
        {
            float targetSec = -1.0f;
            {
                std::unique_lock<std::mutex> lock(s_seekMutex);
                s_seekCv.wait(lock, []() {
                    return !s_running.load() || s_pendingSeekSec >= 0.0f;
                });

                if (!s_running.load())
                    break;

                targetSec = s_pendingSeekSec;
                s_pendingSeekSec = -1.0f;
            }

            if (targetSec >= 0.0f)
            {
                try
                {
                    auto manager = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
                    if (manager)
                    {
                        auto sessions = manager.GetSessions();
                        for (uint32_t i = 0; i < sessions.Size(); ++i)
                        {
                            auto s = sessions.GetAt(i);
                            std::string appId = winrt::to_string(s.SourceAppUserModelId());
                            std::transform(appId.begin(), appId.end(), appId.begin(), ::tolower);
                            if (appId.find("spotify") != std::string::npos)
                            {
                                int64_t ticks = static_cast<int64_t>(targetSec * 10000000.0f);
                                s.TryChangePlaybackPositionAsync(ticks).get();
                                break;
                            }
                        }
                    }
                }
                catch (...) {}
            }

            // Rate-limiting cooldown so Spotify decoder and IPC are never overwhelmed
            std::this_thread::sleep_for(std::chrono::milliseconds(60));
        }
    }
} // namespace

void Start()
{
    if (s_running.load())
        return;

    s_running.store(true);
    s_workerThread = std::thread(WorkerLoop);
    s_seekThread = std::thread(SeekWorkerLoop);
}

void Stop()
{
    if (!s_running.load())
        return;

    s_running.store(false);
    s_seekCv.notify_all();

    if (s_workerThread.joinable())
        s_workerThread.join();
    if (s_seekThread.joinable())
        s_seekThread.join();
}

bool IsRunning()
{
    return s_running.load();
}

SpotifyTrackState GetState()
{
    std::lock_guard<std::mutex> lock(s_stateMutex);
    return s_currentState;
}

void ClearNewImageFlag()
{
    std::lock_guard<std::mutex> lock(s_stateMutex);
    s_currentState.new_image_available = false;
    s_currentState.image_buffer.rgba.clear();
}

void TogglePlayPause()
{
    {
        std::lock_guard<std::mutex> lock(s_stateMutex);
        s_currentState.is_playing = !s_currentState.is_playing;
    }
    DispatchMediaControl(0);
}

void NextTrack()
{
    DispatchMediaControl(1);
}

void PreviousTrack()
{
    DispatchMediaControl(2);
}

void Seek(float targetSec)
{
    if (targetSec < 0.0f)
        targetSec = 0.0f;

    // Optimistically update current position and sync time for immediate response in UI
    {
        std::lock_guard<std::mutex> lock(s_stateMutex);
        s_currentState.position_sec = targetSec;
        s_currentState.last_sync_time = std::chrono::steady_clock::now();
    }

    // Coalesce request into dedicated background seek worker (no dynamic thread allocation)
    {
        std::lock_guard<std::mutex> lock(s_seekMutex);
        s_pendingSeekSec = targetSec;
    }
    s_seekCv.notify_one();
}

} // namespace SpotifyService

