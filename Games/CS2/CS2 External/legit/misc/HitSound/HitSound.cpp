#include "HitSound.h"
#include "hitsounds_data.h"
#include "../../../cs/settings/Settings.h"

#include <Windows.h>
#include <vector>
#include <fstream>
#include <string>
#include <cstring>
#include <algorithm>
#include <mutex>

#pragma comment(lib, "winmm.lib")

namespace {

    const std::vector<unsigned char>* kSoundData[] = {
        nullptr, // None
        nullptr, // Bell (disabled)
        &nem::misc::hitsounds_data::cod,
        &nem::misc::hitsounds_data::fatality,
        &nem::misc::hitsounds_data::phonk,
        &nem::misc::hitsounds_data::bepis,
        &nem::misc::hitsounds_data::sparkle,
        &nem::misc::hitsounds_data::cock,
    };

    // Simple WAV volume scaling - modifies 16-bit PCM samples in memory
    std::vector<unsigned char> ScaleWavVolume(const std::vector<unsigned char>& input, float volume) {
        if (volume >= 1.0f) return input;
        if (volume <= 0.0f) return std::vector<unsigned char>(); // Empty = silence

        std::vector<unsigned char> output = input;

        // Parse WAV header to find data chunk
        if (output.size() < 44) return output; // Too small for valid WAV

        // Check RIFF header
        if (output[0] != 'R' || output[1] != 'I' || output[2] != 'F' || output[3] != 'F')
            return output;

        // Check WAVE format
        if (output[8] != 'W' || output[9] != 'A' || output[10] != 'V' || output[11] != 'E')
            return output;

        // Find "data" chunk
        size_t pos = 12;
        while (pos + 8 <= output.size()) {
            char chunkId[5] = {0};
            std::memcpy(chunkId, &output[pos], 4);
            uint32_t chunkSize = *reinterpret_cast<const uint32_t*>(&output[pos + 4]);

            if (std::strcmp(chunkId, "data") == 0) {
                // Found data chunk - scale samples
                size_t dataStart = pos + 8;
                size_t dataEnd = (std::min)(dataStart + chunkSize, output.size());

                // 16-bit PCM = 2 bytes per sample
                for (size_t i = dataStart; i + 1 < dataEnd; i += 2) {
                    int16_t sample = *reinterpret_cast<int16_t*>(&output[i]);
                    sample = static_cast<int16_t>(sample * volume);
                    *reinterpret_cast<int16_t*>(&output[i]) = sample;
                }
                break;
            }

            pos += 8 + chunkSize;
            // Align to even boundary
            if (chunkSize & 1) pos++;
        }

        return output;
    }

    // Cache for scaled sounds to avoid re-scaling every time
    struct ScaledSoundCache {
        std::vector<unsigned char> data;
        float lastVolume = -1.0f;
        int lastIndex = -1;
    };

    ScaledSoundCache g_scaledCache[kHitSoundCount];
    std::mutex g_soundMutex;

    // File cache to avoid rewriting same wav to disk on every hit
    std::string g_lastTempPath[kHitSoundCount];
    float g_lastTempVolume[kHitSoundCount] = { -1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f };
    bool g_tempValid[kHitSoundCount] = { false, false, false, false, false, false, false, false };

    // Generate a temp file path for the sound
    std::string GetTempSoundPath(int index) {
        char tempPath[MAX_PATH];
        GetTempPathA(MAX_PATH, tempPath);
        std::string filename = "sunset_hitsound_" + std::to_string(index) + ".wav";
        return std::string(tempPath) + filename;
    }

    // Write sound data to temp file for reliable playback
    bool WriteSoundToFile(int index, const std::vector<unsigned char>& data, std::string& outPath) {
        if (data.empty())
            return false;

        outPath = GetTempSoundPath(index);
        std::ofstream file(outPath, std::ios::binary);
        if (!file.is_open())
            return false;

        file.write(reinterpret_cast<const char*>(data.data()), data.size());
        file.close();
        return file.good();
    }

    void PlayByIndex(int index) {
        if (index <= 0 || index >= kHitSoundCount)
            return;
        const auto* data = kSoundData[index];
        if (!data || data->empty())
            return;

        float volume = std::clamp(g_Settings.hitSound.volume, 0.0f, 1.0f);
        if (volume <= 0.0f) return; // muted

        std::lock_guard<std::mutex> lock(g_soundMutex);

        // Get or create scaled version
        auto& cache = g_scaledCache[index];
        const std::vector<unsigned char>* soundToPlay = data;

        if (volume < 1.0f) {
            if (cache.lastVolume != volume || cache.lastIndex != index) {
                cache.data = ScaleWavVolume(*data, volume);
                cache.lastVolume = volume;
                cache.lastIndex = index;
            }
            if (!cache.data.empty()) {
                soundToPlay = &cache.data;
            }
        } else {
            // volume == 1.0f -> use original data, reset cache marker to avoid stale scaled data
            cache.lastVolume = 1.0f;
            cache.lastIndex = index;
        }

        // Use file cache: only rewrite if volume/index changed or file not yet written
        bool needWrite = !g_tempValid[index] || g_lastTempVolume[index] != volume;
        std::string tempPath;
        if (needWrite) {
            if (WriteSoundToFile(index, *soundToPlay, tempPath)) {
                g_lastTempPath[index] = tempPath;
                g_lastTempVolume[index] = volume;
                g_tempValid[index] = true;
            } else {
                // Fallback to memory playback if file write fails
                PlaySoundA(
                    reinterpret_cast<LPCSTR>(soundToPlay->data()),
                    nullptr,
                    SND_ASYNC | SND_MEMORY | SND_NODEFAULT
                );
                return;
            }
        } else {
            tempPath = g_lastTempPath[index];
        }

        PlaySoundA(tempPath.c_str(), nullptr, SND_ASYNC | SND_FILENAME | SND_NODEFAULT);
    }

}

const char* const kHitSoundNames[kHitSoundCount] = {
    "None",
    "Bell (Disabled)",
    "Cod",
    "Fatality",
    "Phonk",
    "Bepis",
    "Sparkle",
    "Cock",
};

void PlayHitSound(int index) {
    PlayByIndex(index);
}

void PlayKillSound(int index) {
    PlayByIndex(index);
}
