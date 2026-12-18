#pragma once
#include "../../ImGui/imgui.h"
#include <d3d11.h>
#include <cstdint>

class Memory;

namespace SpotifyOverlay {
    // Persistent configuration variables
    inline bool g_enabled = true;
    inline bool g_showInMenu = true;
    inline bool g_showOnlyWhenPlaying = false;
    inline bool g_showAlbumArt = true;
    inline bool g_protrudingArt = true;
    inline bool g_showLyrics = true;
    inline bool g_karaokeEffect = true;
    inline bool g_smoothScroll = true;
    inline bool g_showControls = true;
    inline float g_scale = 1.0f;
    inline float g_lyricOffsetMs = 0.0f;
    inline ImVec2 g_position{-1.0f, -1.0f};

    void Initialize(ID3D11Device* device);
    void Shutdown();
    void Render(Memory& mem, std::uintptr_t client);
    void ResetPosition();
}
