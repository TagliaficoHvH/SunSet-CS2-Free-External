#pragma once
#include <string>
#include <vector>
#include <mutex>
#include <atomic>
#include <cstdint>
#include <chrono>

struct LyricLine {
    float time_sec = 0.0f;
    std::string text;
};

struct DecodedImageBuffer {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> rgba;
};

struct SpotifyTrackState {
    bool has_media = false;
    bool is_playing = false;
    std::string title;
    std::string artist;
    std::string album;
    float position_sec = 0.0f;
    float duration_sec = 0.0f;
    std::chrono::steady_clock::time_point last_sync_time;

    // Synced lyrics from active live song
    std::vector<LyricLine> lyrics;
    bool lyrics_loaded = false;

    // Album cover image buffer pending GPU texture upload
    bool new_image_available = false;
    DecodedImageBuffer image_buffer;
};

namespace SpotifyService {
    void Start();
    void Stop();
    bool IsRunning();

    // Thread-safe state snapshot for UI render
    SpotifyTrackState GetState();
    // Consumer marks the pending image buffer as uploaded to GPU
    void ClearNewImageFlag();

    // Live playback controls
    void TogglePlayPause();
    void NextTrack();
    void PreviousTrack();
    void Seek(float targetSec);
}
