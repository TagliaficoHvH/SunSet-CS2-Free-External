#define NOMINMAX
#include "SpotifyOverlay.h"
#include "SpotifyService.h"
#include "SpotifyIconBytes.h"
#include "../../Core/AppState.h"
#include "../app_context.h"
#include "../../ImGui/imgui_internal.h"
#include "../../cs/stb_image.h"
#include "../../cs/memory/memory.h"
#include "../../cs/offsets/offsets.h"
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <chrono>

namespace SpotifyOverlay {
namespace {
    ID3D11Device* s_device = nullptr;
    ID3D11ShaderResourceView* s_albumTexture = nullptr;
    int s_textureWidth = 0;
    int s_textureHeight = 0;

    ID3D11ShaderResourceView* s_spotifyLogoTexture = nullptr;
    int s_spotifyLogoW = 0;
    int s_spotifyLogoH = 0;

    bool s_isDragging = false;
    ImVec2 s_dragOffset{};
    bool s_isScrubbing = false;
    float s_scrubPosSec = 0.0f;
    float s_lastDispatchedSeekSec = -1.0f;
    std::chrono::steady_clock::time_point s_lastSeekDispatchTime{};
    float s_smoothedLyricIndex = 0.0f;
    float s_vinylRotation = 0.0f;

    void UpdateTexture(const DecodedImageBuffer& buffer)
    {
        if (!s_device || buffer.rgba.empty() || buffer.width <= 0 || buffer.height <= 0)
            return;

        if (s_albumTexture)
        {
            s_albumTexture->Release();
            s_albumTexture = nullptr;
        }

        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = static_cast<UINT>(buffer.width);
        desc.Height = static_cast<UINT>(buffer.height);
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_IMMUTABLE;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

        D3D11_SUBRESOURCE_DATA subData{};
        subData.pSysMem = buffer.rgba.data();
        subData.SysMemPitch = static_cast<UINT>(buffer.width * 4);

        ID3D11Texture2D* texture = nullptr;
        HRESULT hr = s_device->CreateTexture2D(&desc, &subData, &texture);
        if (SUCCEEDED(hr) && texture)
        {
            hr = s_device->CreateShaderResourceView(texture, nullptr, &s_albumTexture);
            texture->Release();
            if (SUCCEEDED(hr))
            {
                s_textureWidth = buffer.width;
                s_textureHeight = buffer.height;
            }
        }
    }

    std::string TruncateText(ImFont* font, float fontSize, const std::string& text, float maxWidth)
    {
        if (text.empty() || maxWidth <= 0.0f)
            return text;

        if (font->CalcTextSizeA(fontSize, 10000.0f, 0.0f, text.c_str()).x <= maxWidth)
            return text;

        std::string result = text;
        const std::string ellipsis = "...";
        while (!result.empty())
        {
            result.pop_back();
            std::string candidate = result + ellipsis;
            if (font->CalcTextSizeA(fontSize, 10000.0f, 0.0f, candidate.c_str()).x <= maxWidth)
                return candidate;
        }
        return ellipsis;
    }

    void FormatTime(float totalSec, char* buf, size_t bufSize)
    {
        if (totalSec < 0.0f)
            totalSec = 0.0f;
        int m = static_cast<int>(totalSec) / 60;
        int s = static_cast<int>(totalSec) % 60;
        std::snprintf(buf, bufSize, "%02d:%02d", m, s);
    }

    void EnsureSpotifyLogoTexture()
    {
        if (s_spotifyLogoTexture || !s_device)
            return;

        int channels = 0;
        unsigned char* pixels = stbi_load_from_memory(
            k_spotify_icon_png,
            static_cast<int>(k_spotify_icon_png_size),
            &s_spotifyLogoW, &s_spotifyLogoH, &channels, 4);

        if (!pixels || s_spotifyLogoW <= 0 || s_spotifyLogoH <= 0)
            return;

        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = static_cast<UINT>(s_spotifyLogoW);
        desc.Height = static_cast<UINT>(s_spotifyLogoH);
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_IMMUTABLE;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

        D3D11_SUBRESOURCE_DATA subData{};
        subData.pSysMem = pixels;
        subData.SysMemPitch = static_cast<UINT>(s_spotifyLogoW * 4);

        ID3D11Texture2D* texture = nullptr;
        HRESULT hr = s_device->CreateTexture2D(&desc, &subData, &texture);
        if (SUCCEEDED(hr) && texture)
        {
            hr = s_device->CreateShaderResourceView(texture, nullptr, &s_spotifyLogoTexture);
            texture->Release();
        }

        stbi_image_free(pixels);
    }
} // namespace

void Initialize(ID3D11Device* device)
{
    s_device = device;
    SpotifyService::Start();
}

void Shutdown()
{
    SpotifyService::Stop();
    if (s_albumTexture)
    {
        s_albumTexture->Release();
        s_albumTexture = nullptr;
    }
    if (s_spotifyLogoTexture)
    {
        s_spotifyLogoTexture->Release();
        s_spotifyLogoTexture = nullptr;
    }
}

void ResetPosition()
{
    g_position = ImVec2(-1.0f, -1.0f);
}

static bool IsInGame(Memory& mem, std::uintptr_t client)
{
    uintptr_t localPlayer = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
    if (!localPlayer) return false;

    int team = mem.Read<int>(localPlayer + offset::m_iTeamNum);
    return (team == 2 || team == 3);
}

void Render(Memory& mem, std::uintptr_t client)
{
    if (!g_enabled)
        return;

    EnsureSpotifyLogoTexture();

    auto state = SpotifyService::GetState();

    // Check visibility filter: only when actually in a CS2 match (T/CT team)
    if (g_showOnlyWhenPlaying && !IsInGame(mem, client))
        return;

    // Check menu visibility filter
    if (g_AppState.guiActive && !g_showInMenu)
        return;

    // Upload new album art texture if prepared by background service
    if (state.new_image_available)
    {
        UpdateTexture(state.image_buffer);
        SpotifyService::ClearNewImageFlag();
    }

    ImGuiIO& io = ImGui::GetIO();
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImFont* font = ImGui::GetFont();
    if (!font)
        return;

    // Calculate interpolated playback position
    float currentPos = state.position_sec;
    if (state.is_playing)
    {
        auto now = std::chrono::steady_clock::now();
        float elapsed = std::chrono::duration<float>(now - state.last_sync_time).count();
        currentPos += elapsed;
        if (state.duration_sec > 0.0f && currentPos > state.duration_sec)
            currentPos = state.duration_sec;
    }

    // Update animations
    float dt = io.DeltaTime;
    if (dt <= 0.0f || dt > 0.1f)
        dt = 0.016f;

    if (state.is_playing && !g_disable_animations)
    {
        s_vinylRotation += dt * 0.75f;
        if (s_vinylRotation > 6.2831853f)
            s_vinylRotation -= 6.2831853f;
    }

    // Dimensions
    const float scale = std::clamp(g_scale, 0.70f, 1.60f);
    const float cardWidth = 410.0f * scale;
    const float headerHeight = (g_showControls ? 84.0f : 72.0f) * scale;
    const float lyricsSectionHeight = (g_showLyrics ? 104.0f : 0.0f) * scale;
    const float cardHeight = headerHeight + lyricsSectionHeight;

    // Default position: top-left with comfortable padding
    if (g_position.x < 0.0f || g_position.y < 0.0f)
    {
        g_position = ImVec2(viewport->WorkPos.x + 28.0f, viewport->WorkPos.y + 28.0f);
    }

    // Protruding circular album art metrics (Photo 2 & Photo 1)
    const float artRadius = 42.0f * scale;

    // Clamp inside viewport
    g_position.x = std::clamp(g_position.x, viewport->WorkPos.x + (g_protrudingArt ? artRadius : 4.0f),
                              viewport->WorkPos.x + viewport->WorkSize.x - cardWidth - 4.0f);
    g_position.y = std::clamp(g_position.y, viewport->WorkPos.y + 4.0f,
                              viewport->WorkPos.y + viewport->WorkSize.y - cardHeight - 4.0f);

    const ImVec2 cardMin = g_position;
    const ImVec2 cardMax(cardMin.x + cardWidth, cardMin.y + cardHeight);
    const ImVec2& finalCardMin = cardMin;
    const ImVec2& finalCardMax = cardMax;

    // Layout centers and bounds (defined ONCE to guarantee hitbox and visual alignment)
    const ImVec2 artCenter(
        cardMin.x + (g_protrudingArt ? (artRadius * 0.45f) : (artRadius + 14.0f * scale)),
        cardMin.y + (headerHeight * 0.5f));

    const float contentStartX = g_showAlbumArt
        ? (artCenter.x + artRadius + 15.0f * scale)
        : (cardMin.x + 18.0f * scale);
    const float contentRight = cardMax.x - 16.0f * scale;
    const float contentWidth = contentRight - contentStartX;

    // Row 1: Title
    const float titleY = cardMin.y + 12.0f * scale;
    // Row 2: Artist
    const float artistY = titleY + 19.0f * scale;

    // Row 3: Progress bar + Media controls placed in front of it (centered on this row)
    const float rowCenterY = cardMin.y + (g_showControls ? 57.0f : 52.0f) * scale;

    // Media controls placed in front of (to the right of) the progress bar, centered vertically
    const float btnSpacing = 28.0f * scale;
    const float nextX = contentRight - 10.0f * scale;
    const float playX = nextX - btnSpacing;
    const float prevX = playX - btnSpacing;

    const ImVec2 prevCenter(prevX, rowCenterY);
    const ImVec2 playCenter(playX, rowCenterY);
    const ImVec2 nextCenter(nextX, rowCenterY);

    // Progress bar geometry: shorter, occupying left portion before controls
    const float progEndX = g_showControls ? (prevX - 16.0f * scale) : contentRight;
    const float progStartX = contentStartX;
    const float progW = std::max(20.0f * scale, progEndX - progStartX);
    const float progH = 4.0f * scale;
    const float progY = rowCenterY - 7.0f * scale;
    const float timeY = progY + progH + 3.5f * scale;

    // Official Spotify Logo on top right
    const float logoR = 10.5f * scale;
    const ImVec2 logoCenter(contentRight - 10.5f * scale, cardMin.y + 17.5f * scale);

    // Cursor visibility check (cheat menu open OR windows cursor showing in CS2)
    CURSORINFO ci{sizeof(CURSORINFO)};
    const bool cursorVisible = g_AppState.guiActive || (GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING));

    auto PointInCircle = [](const ImVec2& pt, const ImVec2& c, float r) -> bool {
        float dx = pt.x - c.x;
        float dy = pt.y - c.y;
        return (dx * dx + dy * dy) <= (r * r);
    };

    auto PointInRect = [](const ImVec2& pt, const ImVec2& rMin, const ImVec2& rMax) -> bool {
        return pt.x >= rMin.x && pt.x <= rMax.x && pt.y >= rMin.y && pt.y <= rMax.y;
    };

    const ImVec2 mousePos = io.MousePos;
    const float playHitRadius = 15.0f * scale;
    const float navHitRadius = 13.0f * scale;
    const float logoHitRadius = 14.0f * scale;

    const bool playHover = cursorVisible && g_showControls && PointInCircle(mousePos, playCenter, playHitRadius);
    const bool prevHover = cursorVisible && g_showControls && PointInCircle(mousePos, prevCenter, navHitRadius);
    const bool nextHover = cursorVisible && g_showControls && PointInCircle(mousePos, nextCenter, navHitRadius);
    const bool artHover  = cursorVisible && g_showAlbumArt && PointInCircle(mousePos, artCenter, artRadius);
    const bool logoHover = cursorVisible && PointInCircle(mousePos, logoCenter, logoHitRadius);

    // Progress bar hit test (generous vertical pad for responsive clicking & scrubbing)
    const float progHitPadY = 8.0f * scale;
    const ImVec2 progMin(progStartX, progY - progHitPadY);
    const ImVec2 progMax(progEndX, progY + progH + progHitPadY);
    const bool isOverProgressBar = cursorVisible && PointInRect(mousePos, progMin, progMax);

    // Mouse state & Bulletproof click / transition detection
    static bool s_wasLeftDown = false;
    const bool isLeftDown = ImGui::IsMouseDown(ImGuiMouseButton_Left) || (GetAsyncKeyState(VK_LBUTTON) < 0);
    const bool leftClicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left) || (isLeftDown && !s_wasLeftDown);
    const bool leftReleased = (!isLeftDown && s_wasLeftDown);
    s_wasLeftDown = isLeftDown;

    // 1. Interactive seeking on progress bar: click anywhere or scrub forward/backward
    if (cursorVisible)
    {
        if (leftClicked && isOverProgressBar && state.duration_sec > 0.0f)
        {
            s_isScrubbing = true;
            float scrubRatio = std::clamp((mousePos.x - progStartX) / progW, 0.0f, 1.0f);
            s_scrubPosSec = scrubRatio * state.duration_sec;
            s_lastDispatchedSeekSec = s_scrubPosSec;
            s_lastSeekDispatchTime = std::chrono::steady_clock::now();
            SpotifyService::Seek(s_scrubPosSec);
        }
        else if (s_isScrubbing && isLeftDown && state.duration_sec > 0.0f)
        {
            // Continuous scrubbing: update visual knob & time at full frame rate
            float scrubRatio = std::clamp((mousePos.x - progStartX) / progW, 0.0f, 1.0f);
            s_scrubPosSec = scrubRatio * state.duration_sec;

            // Throttle IPC seek commands to Spotify: at most once every 200ms and ONLY when moved >= 1.0s
            auto now = std::chrono::steady_clock::now();
            float timeSinceLastSeek = std::chrono::duration<float>(now - s_lastSeekDispatchTime).count();
            if (timeSinceLastSeek >= 0.20f && std::abs(s_scrubPosSec - s_lastDispatchedSeekSec) >= 1.0f)
            {
                s_lastDispatchedSeekSec = s_scrubPosSec;
                s_lastSeekDispatchTime = now;
                SpotifyService::Seek(s_scrubPosSec);
            }
        }
        else if (s_isScrubbing && leftReleased)
        {
            // Mouse released: finalize seek to exact position
            if (state.duration_sec > 0.0f && std::abs(s_scrubPosSec - s_lastDispatchedSeekSec) >= 0.05f)
            {
                s_lastDispatchedSeekSec = s_scrubPosSec;
                s_lastSeekDispatchTime = std::chrono::steady_clock::now();
                SpotifyService::Seek(s_scrubPosSec);
            }
            s_isScrubbing = false;
        }
    }
    else
    {
        s_isScrubbing = false;
    }

    if (s_isScrubbing)
    {
        currentPos = s_scrubPosSec;
    }

    // 2. Card dragging continuation
    if (g_AppState.guiActive && s_isDragging && !s_isScrubbing)
    {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            g_position = ImVec2(io.MousePos.x - s_dragOffset.x, io.MousePos.y - s_dragOffset.y);
        }
        else
        {
            s_isDragging = false;
        }
    }
    else
    {
        s_isDragging = false;
    }

    const bool isOverControls = (playHover || prevHover || nextHover || artHover || logoHover || isOverProgressBar || s_isScrubbing);

    const ImVec2 dragMin(cardMin.x - (g_protrudingArt ? artRadius : 0.0f), cardMin.y);
    const ImVec2 dragMax = cardMax;
    const bool isCardHover = cursorVisible && PointInRect(mousePos, dragMin, dragMax);

    if (cursorVisible && leftClicked)
    {
        if (playHover || artHover || logoHover)
        {
            SpotifyService::TogglePlayPause();
        }
        else if (nextHover)
        {
            SpotifyService::NextTrack();
        }
        else if (prevHover)
        {
            SpotifyService::PreviousTrack();
        }
        else if (isOverProgressBar)
        {
            // Handled in scrubbing/click block
        }
        else if (g_AppState.guiActive && isCardHover && !isOverControls)
        {
            s_isDragging = true;
            s_dragOffset = ImVec2(mousePos.x - g_position.x, mousePos.y - g_position.y);
        }
    }

    ImDrawList* drawList = ImGui::GetForegroundDrawList();

    // 1. Draw Card Background (SunSet theme consistency)
    const float cardRounding = 12.0f * scale;
    ImVec4 bgCol = g_popup_background_color;
    bgCol.w = std::max(bgCol.w * 0.94f, 0.88f);

    ImVec4 borderCol = g_menu_accent;
    borderCol.w = (isCardHover || s_isDragging) ? 0.75f : 0.40f;

    // Card drop shadow
    drawList->AddRectFilled(
        ImVec2(cardMin.x + 2.0f, cardMin.y + 3.0f),
        ImVec2(cardMax.x + 2.0f, cardMax.y + 3.0f),
        IM_COL32(0, 0, 0, 70), cardRounding);

    // Card fill
    drawList->AddRectFilled(cardMin, cardMax,
                            ImGui::ColorConvertFloat4ToU32(bgCol), cardRounding);

    // Card border
    drawList->AddRect(cardMin, cardMax,
                      ImGui::ColorConvertFloat4ToU32(borderCol), cardRounding, ImDrawFlags_None, 1.2f);

    // 2. Circular Protruding Album Art (Foto 2 & Foto 1)
    if (g_showAlbumArt)
    {
        // Vinyl drop shadow
        drawList->AddCircleFilled(
            ImVec2(artCenter.x + 2.5f, artCenter.y + 3.5f),
            artRadius + 1.5f, IM_COL32(0, 0, 0, 120), 48);

        if (s_albumTexture)
        {
            // Render circular album cover
            const ImVec2 imgMin(artCenter.x - artRadius, artCenter.y - artRadius);
            const ImVec2 imgMax(artCenter.x + artRadius, artCenter.y + artRadius);
            drawList->AddImageRounded((ImTextureID)s_albumTexture, imgMin, imgMax,
                                      ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
                                      IM_COL32_WHITE, artRadius);

            // Vinyl center spindle hole
            drawList->AddCircleFilled(artCenter, 5.0f * scale,
                                      ImGui::ColorConvertFloat4ToU32(g_menu_accent), 20);
            drawList->AddCircleFilled(artCenter, 2.5f * scale,
                                      IM_COL32(18, 20, 24, 255), 20);

            // Outer glowing accent ring (highlight on artHover)
            ImVec4 ringCol = artHover ? g_menu_accent : borderCol;
            drawList->AddCircle(artCenter, artRadius,
                                ImGui::ColorConvertFloat4ToU32(ringCol), 48, artHover ? 2.2f : 1.8f);
        }
        else
        {
            // Vinyl record disc fallback
            drawList->AddCircleFilled(artCenter, artRadius, IM_COL32(20, 22, 28, 255), 48);
            // Subtle vinyl grooves
            drawList->AddCircle(artCenter, artRadius * 0.86f, IM_COL32(36, 40, 48, 170), 48, 1.0f);
            drawList->AddCircle(artCenter, artRadius * 0.72f, IM_COL32(42, 46, 56, 170), 48, 1.0f);
            drawList->AddCircle(artCenter, artRadius * 0.56f, IM_COL32(36, 40, 48, 170), 48, 1.0f);

            // Inner vinyl label
            ImVec4 labelCol = artHover ? g_menu_accent : borderCol;
            labelCol.w = artHover ? 0.65f : 0.35f;
            drawList->AddCircleFilled(artCenter, artRadius * 0.40f,
                                      ImGui::ColorConvertFloat4ToU32(labelCol), 28);
            drawList->AddCircle(artCenter, artRadius * 0.40f,
                                ImGui::ColorConvertFloat4ToU32(artHover ? g_menu_accent : borderCol), 28, 1.2f);

            // Spotify official logo inside center of fallback vinyl
            const float vinylLogoR = artRadius * 0.26f;
            if (s_spotifyLogoTexture)
            {
                const ImVec2 vMin(artCenter.x - vinylLogoR, artCenter.y - vinylLogoR);
                const ImVec2 vMax(artCenter.x + vinylLogoR, artCenter.y + vinylLogoR);
                drawList->AddImageRounded((ImTextureID)s_spotifyLogoTexture, vMin, vMax,
                                          ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
                                          IM_COL32_WHITE, vinylLogoR);
            }
            else
            {
                drawList->AddCircleFilled(artCenter, vinylLogoR, IM_COL32(30, 215, 96, 255), 24);
                for (int arcIdx = 0; arcIdx < 3; ++arcIdx)
                {
                    float arcRadius = (vinylLogoR * 0.78f) - (arcIdx * (vinylLogoR * 0.24f));
                    ImVec2 arcOrigin(artCenter.x - 0.9f * scale, artCenter.y + (vinylLogoR * 0.40f) + (arcIdx * 0.35f * scale));
                    drawList->PathArcTo(arcOrigin, arcRadius, -2.15f, -0.95f, 12);
                    drawList->PathStroke(IM_COL32(18, 20, 25, 240), ImDrawFlags_None, 1.2f * scale);
                }
            }

            // Outer ring
            drawList->AddCircle(artCenter, artRadius,
                                ImGui::ColorConvertFloat4ToU32(artHover ? g_menu_accent : borderCol), 48, artHover ? 2.2f : 1.5f);
        }
    }

    // 3. Metadata (Enlarged and bold for high readability)
    std::string displayTitle = state.has_media && !state.title.empty()
        ? state.title
        : "No Track Playing";
    std::string displayArtist = state.has_media && !state.artist.empty()
        ? state.artist
        : "Spotify";

    const float titleFontSize = 16.5f * scale;
    const float artistFontSize = 13.5f * scale;

    std::string fitTitle = TruncateText(font, titleFontSize, displayTitle, contentWidth - 36.0f * scale);
    std::string fitArtist = TruncateText(font, artistFontSize, displayArtist, contentWidth - 36.0f * scale);

    drawList->AddText(font, titleFontSize, ImVec2(contentStartX, titleY),
                      ImGui::ColorConvertFloat4ToU32(g_normal_color), fitTitle.c_str());

    drawList->AddText(font, artistFontSize, ImVec2(contentStartX, artistY),
                      ImGui::ColorConvertFloat4ToU32(g_inactive_color), fitArtist.c_str());

    // Spotify authentic official logo on top-right (no missing font glyph diamonds!)
    const ImVec2 logoMin(logoCenter.x - logoR, logoCenter.y - logoR);
    const ImVec2 logoMax(logoCenter.x + logoR, logoCenter.y + logoR);

    if (s_spotifyLogoTexture)
    {
        ImU32 logoTint = logoHover ? IM_COL32(255, 255, 255, 255) : IM_COL32(235, 235, 235, 240);
        if (logoHover)
        {
            drawList->AddCircleFilled(logoCenter, logoR + 2.0f * scale, IM_COL32(30, 215, 96, 70), 24);
        }
        drawList->AddImage((ImTextureID)s_spotifyLogoTexture, logoMin, logoMax,
                           ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), logoTint);
    }
    else
    {
        const ImU32 greenCol = logoHover ? IM_COL32(45, 245, 120, 255) : IM_COL32(30, 215, 96, 255);
        drawList->AddCircleFilled(logoCenter, logoR, greenCol, 24);
        for (int arcIdx = 0; arcIdx < 3; ++arcIdx)
        {
            float arcRadius = (logoR * 0.78f) - (arcIdx * 2.1f * scale);
            ImVec2 arcOrigin(logoCenter.x - 0.9f * scale, logoCenter.y + (logoR * 0.40f) + (arcIdx * 0.35f * scale));
            drawList->PathArcTo(arcOrigin, arcRadius, -2.15f, -0.95f, 12);
            drawList->PathStroke(IM_COL32(18, 20, 25, 240), ImDrawFlags_None, 1.35f * scale);
        }
    }

    // Playing indicator pulse dot
    if (state.is_playing)
    {
        float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(ImGui::GetTime()) * 3.5f);
        ImVec4 dotCol = g_menu_accent;
        dotCol.w = 0.6f + 0.4f * pulse;
        drawList->AddCircleFilled(ImVec2(logoCenter.x - 16.0f * scale, logoCenter.y),
                                  2.8f * scale, ImGui::ColorConvertFloat4ToU32(dotCol), 12);
    }

    // 4. Progress Bar (shorter, with interactive click & scrub seeking)
    const float duration = state.duration_sec > 0.0f ? state.duration_sec : 1.0f;
    const float progressRatio = std::clamp(currentPos / duration, 0.0f, 1.0f);
    const float actualProgH = (isOverProgressBar || s_isScrubbing) ? (progH + 1.2f * scale) : progH;

    // Track background
    drawList->AddRectFilled(
        ImVec2(progStartX, progY),
        ImVec2(progEndX, progY + actualProgH),
        ImGui::ColorConvertFloat4ToU32(ImVec4(g_line_color.x, g_line_color.y, g_line_color.z, 0.55f)),
        actualProgH * 0.5f);

    // Progress fill
    const float fillWidth = progW * progressRatio;
    if (fillWidth > 0.5f)
    {
        drawList->AddRectFilled(
            ImVec2(progStartX, progY),
            ImVec2(progStartX + fillWidth, progY + actualProgH),
            ImGui::ColorConvertFloat4ToU32(g_menu_accent),
            actualProgH * 0.5f);
    }

    // Knob with expansion and soft glow when hovered or scrubbing
    const float knobRadius = (isOverProgressBar || s_isScrubbing) ? (4.6f * scale) : (3.2f * scale);
    const ImVec2 knobCenter(progStartX + fillWidth, progY + actualProgH * 0.5f);

    if (isOverProgressBar || s_isScrubbing)
    {
        drawList->AddCircleFilled(knobCenter, knobRadius + 2.5f * scale,
                                  ImGui::ColorConvertFloat4ToU32(ImVec4(g_menu_accent.x, g_menu_accent.y, g_menu_accent.z, 0.40f)), 16);
    }
    drawList->AddCircleFilled(knobCenter, knobRadius,
                              ImGui::ColorConvertFloat4ToU32(g_normal_color), 16);

    // Timestamps directly below the shorter progress bar
    char curTimeStr[16]{};
    char totalTimeStr[16]{};
    FormatTime(currentPos, curTimeStr, sizeof(curTimeStr));
    FormatTime(state.duration_sec, totalTimeStr, sizeof(totalTimeStr));
    char timeDisplay[36]{};
    std::snprintf(timeDisplay, sizeof(timeDisplay), "%s / %s", curTimeStr, totalTimeStr);

    const float timeFontSize = 11.0f * scale;
    drawList->AddText(font, timeFontSize, ImVec2(progStartX, timeY),
                      ImGui::ColorConvertFloat4ToU32(g_inactive_color), timeDisplay);

    // 5. Media Controls Rendering (placed in front of the progress bar, centered vertically)
    if (g_showControls)
    {
        // Previous button: |<<
        drawList->AddText(font, 13.5f * scale,
                          ImVec2(prevCenter.x - 6.0f * scale, prevCenter.y - 6.8f * scale),
                          prevHover ? ImGui::ColorConvertFloat4ToU32(g_menu_accent)
                                    : ImGui::ColorConvertFloat4ToU32(g_normal_color),
                          "\xEF\x81\x88"); // fa-step-backward

        // Play / Pause circular button background (Photo 2)
        const float playRadius = 14.0f * scale;
        drawList->AddCircleFilled(playCenter, playRadius,
                                  playHover ? ImGui::ColorConvertFloat4ToU32(g_menu_accent)
                                            : IM_COL32(255, 255, 255, 22), 24);
        drawList->AddCircle(playCenter, playRadius,
                            playHover ? ImGui::ColorConvertFloat4ToU32(g_menu_accent)
                                      : ImGui::ColorConvertFloat4ToU32(g_line_color), 24, 1.0f);

        const char* playIcon = state.is_playing ? "\xEF\x81\x8C" : "\xEF\x81\x8B"; // fa-pause / fa-play
        const float playIconOffsetX = (state.is_playing ? 4.8f : 3.8f) * scale;
        drawList->AddText(font, 14.0f * scale,
                          ImVec2(playCenter.x - playIconOffsetX, playCenter.y - 7.0f * scale),
                          playHover ? IM_COL32(18, 20, 25, 255)
                                    : ImGui::ColorConvertFloat4ToU32(g_normal_color),
                          playIcon);

        // Next button: >>| (fa-step-forward)
        drawList->AddText(font, 13.5f * scale,
                          ImVec2(nextCenter.x - 6.0f * scale, nextCenter.y - 6.8f * scale),
                          nextHover ? ImGui::ColorConvertFloat4ToU32(g_menu_accent)
                                    : ImGui::ColorConvertFloat4ToU32(g_normal_color),
                          "\xEF\x81\x91"); // fa-step-forward (>>|)
    }

    // 6. Lyrics Section with Karaoke Fill Sweep Animation (Foto 3: large prominent readable lyrics)
    if (g_showLyrics)
    {
        const float divY = finalCardMin.y + headerHeight;
        // Subtle divider line
        drawList->AddLine(
            ImVec2(finalCardMin.x + 14.0f * scale, divY),
            ImVec2(finalCardMax.x - 14.0f * scale, divY),
            ImGui::ColorConvertFloat4ToU32(ImVec4(g_line_color.x, g_line_color.y, g_line_color.z, 0.45f)),
            1.0f);

        const float lyricAreaX = finalCardMin.x + 18.0f * scale;
        const float lyricAreaW = cardWidth - 36.0f * scale;
        const float lyricLineH = 29.0f * scale;
        const float lyricStartY = divY + 8.0f * scale;

        if (!state.has_media || state.lyrics.empty())
        {
            // Placeholder when no synced lyrics available
            const char* emptyMsg = !state.has_media
                ? "Waiting for playback..."
                : (state.lyrics_loaded ? "[ Instrumental ]" : "Searching lyrics...");
            const float msgFontSize = 13.0f * scale;
            const float msgW = font->CalcTextSizeA(msgFontSize, 10000.0f, 0.0f, emptyMsg).x;
            const float msgX = finalCardMin.x + (cardWidth - msgW) * 0.5f;
            const float msgY = lyricStartY + 28.0f * scale;

            drawList->AddText(font, msgFontSize, ImVec2(msgX, msgY),
                              ImGui::ColorConvertFloat4ToU32(g_inactive_color), emptyMsg);
        }
        else
        {
            // Find active lyric line index based on time + lyric offset
            const float adjustedTime = currentPos + (g_lyricOffsetMs / 1000.0f);
            int activeIndex = -1;
            for (size_t i = 0; i < state.lyrics.size(); ++i)
            {
                if (adjustedTime >= state.lyrics[i].time_sec)
                    activeIndex = static_cast<int>(i);
                else
                    break;
            }

            // Smooth scrolling interpolation
            const float targetIndexFloat = (activeIndex >= 0) ? static_cast<float>(activeIndex) : -0.3f;
            if (g_smoothScroll && !g_disable_animations)
            {
                s_smoothedLyricIndex += (targetIndexFloat - s_smoothedLyricIndex) *
                                        (1.0f - std::exp(-dt * 10.0f));
            }
            else
            {
                s_smoothedLyricIndex = targetIndexFloat;
            }

            // Calculate progress of the current active line for karaoke effect
            float lineProgress = 0.0f;
            if (activeIndex >= 0)
            {
                float lineStart = state.lyrics[activeIndex].time_sec;
                float lineEnd = (activeIndex + 1 < static_cast<int>(state.lyrics.size()))
                    ? state.lyrics[activeIndex + 1].time_sec
                    : (lineStart + 4.0f);
                float lineGap = std::max(0.4f, lineEnd - lineStart);

                const auto& activeItem = state.lyrics[activeIndex];
                float charCount = static_cast<float>(activeItem.text.length());
                float estimatedVocalDuration;
                if (lineGap <= 3.0f)
                {
                    estimatedVocalDuration = lineGap * 0.90f;
                }
                else
                {
                    float naturalSingingTime = charCount * 0.088f + 0.8f;
                    estimatedVocalDuration = std::min(lineGap - 0.35f, std::max(1.6f, naturalSingingTime));
                }

                lineProgress = std::clamp((adjustedTime - lineStart) / estimatedVocalDuration, 0.0f, 1.0f);
            }

            // Clip lyrics strictly to the lyrics box area
            drawList->PushClipRect(
                ImVec2(lyricAreaX, divY + 2.0f),
                ImVec2(finalCardMax.x - 12.0f * scale, finalCardMax.y - 6.0f * scale),
                true);

            // Center slot for active line
            const float centerSlotY = lyricStartY + lyricLineH;
            const float scrollOffset = (s_smoothedLyricIndex - (activeIndex >= 0 ? static_cast<float>(activeIndex) : 0.0f)) * lyricLineH;

            // Render visible lines: previous line (-1), current (0), next line (+1)
            for (int offset = -1; offset <= 1; ++offset)
            {
                int lineIdx = (activeIndex >= 0) ? (activeIndex + offset) : (offset == 1 ? 0 : -99);
                if (lineIdx < 0 || lineIdx >= static_cast<int>(state.lyrics.size()))
                {
                    if (activeIndex == -1 && offset == 0)
                    {
                        // Intro state before first lyric
                        const char* introMsg = "[ Intro ]";
                        const float actFontSize = 17.0f * scale;
                        const float lineY = centerSlotY - scrollOffset;
                        drawList->AddText(font, actFontSize, ImVec2(lyricAreaX, lineY),
                                          ImGui::ColorConvertFloat4ToU32(g_inactive_color), introMsg);
                    }
                    continue;
                }

                const auto& item = state.lyrics[lineIdx];
                if (item.text.empty())
                    continue;

                const float lineY = centerSlotY + (offset * lyricLineH) - scrollOffset;

                if (offset == 0 && activeIndex >= 0)
                {
                    // === CURRENT ACTIVE LINE (Foto 3: large, vibrant, readable) ===
                    const float actFontSize = 17.0f * scale;
                    std::string lineText = TruncateText(font, actFontSize, item.text, lyricAreaW);
                    const float textWidth = font->CalcTextSizeA(actFontSize, 10000.0f, 0.0f, lineText.c_str()).x;

                    // 1. Draw base text (muted / inactive)
                    ImVec4 baseCol = g_inactive_color;
                    baseCol.w = 0.55f;
                    drawList->AddText(font, actFontSize, ImVec2(lyricAreaX, lineY),
                                      ImGui::ColorConvertFloat4ToU32(baseCol), lineText.c_str());

                    // 2. Draw Karaoke highlight sweep (Photo 3: cyan / theme accent with glowing clip rect!)
                    if (g_karaokeEffect)
                    {
                        const float highlightWidth = textWidth * lineProgress;
                        if (highlightWidth > 0.5f)
                        {
                            drawList->PushClipRect(
                                ImVec2(lyricAreaX - 2.0f, lineY - 4.0f),
                                ImVec2(lyricAreaX + highlightWidth, lineY + actFontSize + 6.0f),
                                true);

                            // Subtle soft text glow
                            ImVec4 glowCol = g_menu_accent;
                            glowCol.w = 0.35f;
                            drawList->AddText(font, actFontSize, ImVec2(lyricAreaX + 0.5f, lineY + 0.5f),
                                              ImGui::ColorConvertFloat4ToU32(glowCol), lineText.c_str());

                            // Highlight text in bright accent
                            drawList->AddText(font, actFontSize, ImVec2(lyricAreaX, lineY),
                                              ImGui::ColorConvertFloat4ToU32(g_menu_accent), lineText.c_str());

                            drawList->PopClipRect();
                        }
                    }
                }
                else
                {
                    // === PREVIOUS (-1) OR UPCOMING (+1) LINE ===
                    const float dimFontSize = 13.5f * scale;
                    std::string lineText = TruncateText(font, dimFontSize, item.text, lyricAreaW);

                    ImVec4 dimCol = g_inactive_color;
                    dimCol.w = (offset == -1) ? 0.35f : 0.50f;

                    drawList->AddText(font, dimFontSize, ImVec2(lyricAreaX, lineY + 1.0f),
                                      ImGui::ColorConvertFloat4ToU32(dimCol), lineText.c_str());
                }
            }

            drawList->PopClipRect();
        }
    }
}

} // namespace SpotifyOverlay
