#include "AutoAccept.h"
#include "../../../cs/offsets/offsets.h"
#include "../../../Core/AppState.h"

#include <Windows.h>
#include <thread>
#include <vector>
#include <atomic>
#include <chrono>
#include <cmath>
#include <algorithm>

// Global in-game state flag visible across other features
bool g_inGame = false;

// Stop flag for graceful shutdown
static std::atomic<bool> g_stopAutoAccept{ false };

void StopAutoAccept()
{
    g_stopAutoAccept = true;
}

namespace
{
    // Color tolerance and button thresholds
    constexpr int kColorTolerance = 22;
    constexpr int kMinGreenPixels = 350;
    constexpr int kMinButtonWidth = 60;
    constexpr int kMinButtonHeight = 20;

    // Checks if player is currently in an active match
    static bool ReadInGame(Memory& mem, std::uintptr_t client)
    {
        try
        {
            if (offset::dwLocalPlayerPawn == 0)
                return false;

            uintptr_t localPawn = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
            if (!localPawn)
                return false;

            int team = mem.Read<int>(localPawn + offset::m_iTeamNum);
            int health = mem.Read<int>(localPawn + offset::m_iHealth);

            // Valid team (2 = T, 3 = CT) and alive
            return (team == 2 || team == 3) && (health > 0 && health <= 100);
        }
        catch (...)
        {
            return false;
        }
    }

    // Ensures CS2 is restored and focused so clicks are guaranteed to register
    static bool EnsureForegroundCS2()
    {
        HWND hwnd_cs2 = FindWindowA(NULL, "Counter-Strike 2");
        if (!hwnd_cs2)
            return false;

        HWND hwndForeground = GetForegroundWindow();
        if (hwndForeground == hwnd_cs2)
            return true;

        DWORD fgThread = hwndForeground ? GetWindowThreadProcessId(hwndForeground, nullptr) : 0;
        DWORD thisThread = GetCurrentThreadId();
        if (fgThread && fgThread != thisThread)
            AttachThreadInput(fgThread, thisThread, TRUE);

        ShowWindow(hwnd_cs2, SW_RESTORE);
        BringWindowToTop(hwnd_cs2);
        SetWindowPos(hwnd_cs2, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        SetWindowPos(hwnd_cs2, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        SetForegroundWindow(hwnd_cs2);
        SetActiveWindow(hwnd_cs2);
        SetFocus(hwnd_cs2);

        if (fgThread && fgThread != thisThread)
            AttachThreadInput(fgThread, thisThread, FALSE);

        std::this_thread::sleep_for(std::chrono::milliseconds(80));
        return GetForegroundWindow() == hwnd_cs2;
    }

    // Checks if an RGB pixel matches the CS2 "ACCEPT" button colors
    inline bool IsGreenPixel(uint8_t r, uint8_t g, uint8_t b)
    {
        // Primary button green #36B752 (54, 183, 82)
        const int r1 = 54, g1 = 183, b1 = 82;
        // Dark gradient green #143D0B (20, 61, 11)
        const int r2 = 20, g2 = 61, b2 = 11;
        // Secondary hover/active green #288C3A (40, 140, 58)
        const int r3 = 40, g3 = 140, b3 = 58;

        auto withinTol = [&](int cr, int cg, int cb, int tr, int tg, int tb) -> bool {
            return std::abs(cr - tr) <= kColorTolerance &&
                   std::abs(cg - tg) <= kColorTolerance &&
                   std::abs(cb - tb) <= kColorTolerance;
        };

        if (withinTol(r, g, b, r1, g1, b1) || withinTol(r, g, b, r2, g2, b2) || withinTol(r, g, b, r3, g3, b3))
            return true;

        // General vibrant green dominance check (typical of CS2 accept button)
        if (g > (r + 38) && g > (b + 38) && g >= 85)
            return true;

        return false;
    }

    // Performs mouse click and posts window messages
    static void ClickAcceptButton(int clickX, int clickY)
    {
        HWND hwnd_cs2 = FindWindowA(NULL, "Counter-Strike 2");
        if (hwnd_cs2)
            EnsureForegroundCS2();

        auto performClick = [&](int cx, int cy) {
            INPUT inputs[2] = {};
            inputs[0].type = INPUT_MOUSE;
            inputs[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
            inputs[1].type = INPUT_MOUSE;
            inputs[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
            SendInput(2, inputs, sizeof(INPUT));

            if (hwnd_cs2)
            {
                POINT ptClientTopLeft{ 0, 0 };
                ClientToScreen(hwnd_cs2, &ptClientTopLeft);
                int clientX = cx - ptClientTopLeft.x;
                int clientY = cy - ptClientTopLeft.y;
                LPARAM lParam = MAKELPARAM(clientX, clientY);
                PostMessageA(hwnd_cs2, WM_LBUTTONDOWN, MK_LBUTTON, lParam);
                PostMessageA(hwnd_cs2, WM_LBUTTONUP, 0, lParam);
            }
        };

        // 3 quick pulses with micro-jitter to ensure CS2 UI registers the click
        for (int attempt = 0; attempt < 3; ++attempt)
        {
            int jitterX = clickX + (attempt == 0 ? 0 : (attempt == 1 ? 2 : -2));
            int jitterY = clickY;
            SetCursorPos(jitterX, jitterY);
            std::this_thread::sleep_for(std::chrono::milliseconds(attempt == 0 ? 45 : 25));
            performClick(jitterX, jitterY);
            std::this_thread::sleep_for(std::chrono::milliseconds(35));
        }
    }

    // Fast GDI-based screen capture and color analysis
    static bool DetectAndClickAcceptButton()
    {
        int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
        int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
        int screenWidth = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        int screenHeight = GetSystemMetrics(SM_CYVIRTUALSCREEN);

        if (screenWidth <= 0 || screenHeight <= 0)
            return false;

        // Determine Region of Interest (ROI) around the CS2 window center
        RECT wndRect{};
        HWND hwnd_cs2 = FindWindowA(NULL, "Counter-Strike 2");
        int roiLeft = 0, roiTop = 0, roiWidth = 0, roiHeight = 0;

        if (hwnd_cs2 && GetWindowRect(hwnd_cs2, &wndRect))
        {
            int wndW = wndRect.right - wndRect.left;
            int wndH = wndRect.bottom - wndRect.top;
            if (wndW <= 0 || wndH <= 0) return false;

            roiWidth = static_cast<int>(wndW * 0.65f);
            roiHeight = static_cast<int>(wndH * 0.65f);
            int wndCX = wndRect.left + wndW / 2;
            int wndCY = wndRect.top + wndH / 2;

            roiLeft = (std::max)(vx, wndCX - roiWidth / 2);
            roiTop = (std::max)(vy, wndCY - roiHeight / 2);
            roiWidth = (std::min)(roiWidth, (vx + screenWidth) - roiLeft);
            roiHeight = (std::min)(roiHeight, (vy + screenHeight) - roiTop);
        }
        else
        {
            // Center of the primary virtual screen
            roiWidth = static_cast<int>(screenWidth * 0.5f);
            roiHeight = static_cast<int>(screenHeight * 0.5f);
            roiLeft = vx + (screenWidth - roiWidth) / 2;
            roiTop = vy + (screenHeight - roiHeight) / 2;
        }

        if (roiWidth <= 0 || roiHeight <= 0)
            return false;

        // Create GDI Device Contexts
        HDC hdcScreen = GetDC(NULL);
        if (!hdcScreen)
            return false;

        HDC hdcMem = CreateCompatibleDC(hdcScreen);
        if (!hdcMem)
        {
            ReleaseDC(NULL, hdcScreen);
            return false;
        }

        HBITMAP hbmScreen = CreateCompatibleBitmap(hdcScreen, roiWidth, roiHeight);
        if (!hbmScreen)
        {
            DeleteDC(hdcMem);
            ReleaseDC(NULL, hdcScreen);
            return false;
        }

        HBITMAP hbmOld = static_cast<HBITMAP>(SelectObject(hdcMem, hbmScreen));

        // Blit ROI from screen into memory DC
        BitBlt(hdcMem, 0, 0, roiWidth, roiHeight, hdcScreen, roiLeft, roiTop, SRCCOPY | CAPTUREBLT);

        // Extract raw 32-bit BGRA pixel array using GetDIBits (fast sub-millisecond memory transfer)
        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = roiWidth;
        bmi.bmiHeader.biHeight = -roiHeight; // Top-down DIB
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        const size_t totalPixels = static_cast<size_t>(roiWidth) * roiHeight;
        std::vector<uint32_t> pixels(totalPixels);

        GetDIBits(hdcMem, hbmScreen, 0, roiHeight, pixels.data(), &bmi, DIB_RGB_COLORS);

        // Cleanup GDI objects immediately
        SelectObject(hdcMem, hbmOld);
        DeleteObject(hbmScreen);
        DeleteDC(hdcMem);
        ReleaseDC(NULL, hdcScreen);

        // Scan pixels in memory (takes < 0.3ms)
        int greenPixelCount = 0;
        int minX = INT_MAX, minY = INT_MAX, maxX = -1, maxY = -1;
        long long sumX = 0, sumY = 0;

        for (int y = 0; y < roiHeight; ++y)
        {
            const uint32_t* row = &pixels[y * roiWidth];
            for (int x = 0; x < roiWidth; ++x)
            {
                uint32_t pixel = row[x];
                uint8_t b = static_cast<uint8_t>(pixel & 0xFF);
                uint8_t g = static_cast<uint8_t>((pixel >> 8) & 0xFF);
                uint8_t r = static_cast<uint8_t>((pixel >> 16) & 0xFF);

                if (IsGreenPixel(r, g, b))
                {
                    greenPixelCount++;
                    sumX += x;
                    sumY += y;

                    if (x < minX) minX = x;
                    if (y < minY) minY = y;
                    if (x > maxX) maxX = x;
                    if (y > maxY) maxY = y;
                }
            }
        }

        const int bboxW = (maxX >= minX) ? (maxX - minX + 1) : 0;
        const int bboxH = (maxY >= minY) ? (maxY - minY + 1) : 0;

        // Button geometry validation: button must have solid green area and rectangular aspect
        if (greenPixelCount >= kMinGreenPixels && bboxW >= kMinButtonWidth && bboxH >= kMinButtonHeight)
        {
            int clickX = roiLeft + (minX + maxX) / 2;
            int clickY = roiTop + (minY + maxY) / 2;
            ClickAcceptButton(clickX, clickY);
            return true;
        }

        // Fallback check using centroid if button is slightly fragmented
        if (greenPixelCount >= (kMinGreenPixels * 2))
        {
            int clickX = roiLeft + static_cast<int>(sumX / greenPixelCount);
            int clickY = roiTop + static_cast<int>(sumY / greenPixelCount);
            ClickAcceptButton(clickX, clickY);
            return true;
        }

        return false;
    }
}

// Main background worker thread for AutoAccept
void AutoAcceptMatchByQueue(Memory& mem, std::uintptr_t client)
{
    while (!g_stopAutoAccept)
    {
        // Only run if AutoAccept toggle is enabled in settings
        if (!g_Settings.misc.autoAccept)
        {
            g_inGame = false;
            std::this_thread::sleep_for(std::chrono::milliseconds(1500));
            continue;
        }

        // Check if currently inside an active game
        bool inGame = ReadInGame(mem, client);
        g_inGame = inGame;

        if (inGame)
        {
            // Paused while playing a match
            std::this_thread::sleep_for(std::chrono::milliseconds(3000));
            continue;
        }

        // In lobby / queue: perform lightweight GDI scan
        bool clicked = DetectAndClickAcceptButton();

        if (clicked)
        {
            // Wait 7 seconds for the match to transition or load
            std::this_thread::sleep_for(std::chrono::milliseconds(7000));
        }
        else
        {
            // Scan interval in queue
            std::this_thread::sleep_for(std::chrono::milliseconds(1200));
        }
    }
}