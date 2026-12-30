#define IMGUI_DEFINE_MATH_OPERATORS
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _CRT_SECURE_NO_DEPRECATE

#include <Windows.h>
#include <d3d11.h>
#include <dwmapi.h>
#include <windowsx.h>
#include <timeapi.h>
#pragma comment(lib, "winmm.lib")

#include <chrono>
#include <thread>
#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <unordered_map>
#include <cmath>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <exception>

#include "ImGui/imgui.h"
#include "ImGui/imgui_impl_dx11.h"
#include "ImGui/imgui_impl_win32.h"
#include "ImGui/imgui_internal.h"

// Gui V2 menu
#include "gui_v2/menu.h"
#include "gui_v2/app_context.h"
#include "gui_v2/spotify/SpotifyOverlay.h"
#include "gui_v2/pages/esp_preview.h"

// Feature includes
#include "legit/esp/esp.h"
#include "legit/chams/chams.h"
#include "legit/vischeck/vischeck_manager.h"
#include "legit/aimbot/aimbot.h"
#include "legit/aimbot/TriggerBot/TriggerBot.h"
#include "legit/aimbot/rcs/rcs.h"
#include "legit/aimbot/SemiRage/SemiRage.h"
#include "legit/aimbot/AutoKnife/AutoKnife.h"
#include "legit/aimbot/AutoZeus/AutoZeus.h"
#include "legit/misc/JumpThrow/JumpThrow.h"
#include "legit/misc/FakeAngles/FakeAngles.h"
#include "legit/misc/AutoAccept/AutoAccept.h"
#include "legit/misc/NoFlash/NoFlash.h"
#include "legit/misc/NoSmoke/NoSmoke.h"
#include "legit/misc/Watermark/watermark.h"
#include "legit/misc/KeybindIndicator/KeybindIndicator.h"
#include "legit/misc/Stats/Stats.h"
#include "legit/visuals/Radar/Radar.h"
#include "legit/visuals/HitMarkers/HitMarkers.h"
#include "legit/misc/BHop/BHop.h"
#include "cs/gameevents/GameEventManager.h"
#include "legit/misc/SmokeTimer/SmokeTimer.h"
#include "legit/misc/GrenadePrediction/GrenadePrediction.h"
#include "legit/misc/ViewModel/ViewModel.h"
#include "legit/misc/EdgeJump/EdgeJump.h"
#include "legit/misc/QuickSwitch/QuickSwitch.h"
#include "legit/misc/FastReload/FastReload.h"
#include "legit/misc/AntiAFK/AntiAFK.h"
#include "legit/misc/StreamProof/StreamProof.h"
#include "legit/misc/DiscordRPC/DiscordRPC.h"
#include "legit/aimbot/Backtrack/Backtrack.h"
#include "legit/visuals/SpectatorList/SpectatorList.h"

// Core includes
#include "cs/auth/auth.h"
#include "cs/game_globals.h"
#include "cs/offsets/offsets.h"
#include "cs/memory/memory.h"
#include "cs/render/render.h"
#include "cs/settings/Settings.h"
#include "cs/settings/CheckboxKeybinds.h"
#include "cs/settings/Theme.h"
#include "cs/configmanager/ConfigManager.h"
#include "cs/cloudconfig/CloudConfig.h"
#include "cs/gamemonitor/GameMonitor.h"
#include "cs/offsets/OffsetUpdater.h"

// Core utilities
#include "Core/Utilities.h"
#include "Core/Application.h"
#include "Core/AppState.h"

// Assets
#include "Assets/Arabic.h"
#include "Assets/Icons.h"
#include "Assets/PlusJakartaSans-Bold_embedded.h"
#include "Assets/PlusJakartaSans-Regular_embedded.h"
#include "Assets/Bytes/Bytesa.h"
#include "Assets/ImageManager/Manager.h"
#include "FA_Solid_Embedded.h"

#pragma comment(lib, "wininet.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dwmapi.lib")



// ============================================================================
// FORWARD DECLARATIONS
// ============================================================================
extern Memory mem;
extern std::uintptr_t client;
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

// ============================================================================
// UI SCALING (from SunSet Roblox)
// ============================================================================
namespace UIScale {
    constexpr float BASE_WIDTH = 1060.0f;
    constexpr float BASE_HEIGHT = 700.0f;
    constexpr float MIN_SCALE = 0.65f;
    constexpr float MAX_SCALE = 2.0f;
    inline float current = 1.0f;

    inline float Update(float window_width) {
        current = std::clamp(window_width / BASE_WIDTH, MIN_SCALE, MAX_SCALE);
        return current;
    }
    inline float Get() { return current; }
    inline float S(float v) { return v * current; }
    inline ImVec2 S(const ImVec2& v) { return ImVec2(v.x * current, v.y * current); }
}

// ============================================================================
// APPLICATION STATE (struct defined in Core/AppState.h)
// ============================================================================
AppState g_AppState;

ImFont* g_UiFont = nullptr;
ImFont* g_UiFontBold = nullptr;
ImFont* g_UiFontRegular = nullptr;


// ============================================================================
// DIRECTX RESOURCES (RAII wrapper)
// ============================================================================
class D3DResources {
public:
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    IDXGISwapChain* swapChain = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;

    ~D3DResources() { Cleanup(); }

    void Cleanup() {
        if (rtv) { rtv->Release(); rtv = nullptr; }
        if (swapChain) { swapChain->Release(); swapChain = nullptr; }
        if (context) { context->Release(); context = nullptr; }
        if (device) { device->Release(); device = nullptr; }
    }

    bool Initialize(HWND hwnd) {
        DXGI_SWAP_CHAIN_DESC sd = {};
        sd.BufferDesc.RefreshRate = { 144, 1 };
        sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.SampleDesc.Count = 1;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.BufferCount = 2;
        sd.OutputWindow = hwnd;
        sd.Windowed = TRUE;
        sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;

        constexpr D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
        D3D_FEATURE_LEVEL level;

        if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
            0, levels, 2, D3D11_SDK_VERSION, &sd, &swapChain, &device, &level, &context))) {
            return false;
        }

        ID3D11Texture2D* backBuffer = nullptr;
        if (SUCCEEDED(swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer)))) {
            device->CreateRenderTargetView(backBuffer, nullptr, &rtv);
            backBuffer->Release();
            return true;
        }
        return false;
    }
};

// ============================================================================
// GLOBAL STATE
// ============================================================================
static ImageRender g_ImageRenderer;
static bool g_ImageLoaded = false;
ImFont* ArabicFont = nullptr;
static HWND g_cs2Hwnd = nullptr;

// ============================================================================
// ANIMATION HELPERS
// ============================================================================
namespace AnimationHelper {
    inline float EaseOutCubic(float t) {
        return 1.0f - powf(1.0f - t, 3.0f);
    }

    inline float EaseInOutCubic(float t) {
        return t < 0.5f ? 4.0f * t * t * t : 1.0f - powf(-2.0f * t + 2.0f, 3.0f) / 2.0f;
    }

    inline float Lerp(float a, float b, float t) {
        return a + (b - a) * t;
    }

    inline ImVec4 LerpColor(const ImVec4& a, const ImVec4& b, float t) {
        return ImVec4(
            Lerp(a.x, b.x, t),
            Lerp(a.y, b.y, t),
            Lerp(a.z, b.z, t),
            Lerp(a.w, b.w, t)
        );
    }
}


// ============================================================================
// OVERLAY RENDERING
// ============================================================================
namespace Overlay {
    void DrawAimbotFOV() {
        // Draw whenever the Enable checkbox is on — the keybind only gates
        // whether the aimbot actually aims, not whether its FOV is visible.
        if (!g_Settings.aimbot.drawFov || !g_Settings.aimbot.enabled || IsCheckboxFeatureActive("Semi-Rage"))
            return;

        // Optional: solo dibujar el circulo mientras el aimbot este activo
        // (tecla mantenida en Hold, toggle on, o Always).
        if (g_Settings.aimbot.drawFovOnlyWhenActive && !IsCheckboxFeatureActive("Aimbot"))
            return;

        float fovRadius = g_Settings.aimbot.fov;
        if (client && offset::dwLocalPlayerPawn) {
            uintptr_t localPawn = GameGlobals::GetLocalPawn(mem, client);
            if (localPawn) {
                uint16_t weaponId = GetCurrentWeaponIndex(mem, client, localPawn);
                fovRadius = g_Settings.aimbot.GetEffectiveFov(weaponId);
            }
        }

        ImU32 fovColor;

        switch (g_Settings.aimbot.fovColorMode) {
        case ColorMode::Rainbow: {
            static float rainbowTime = 0.0f;
            rainbowTime += ImGui::GetIO().DeltaTime * (g_Settings.aimbot.fovColorSpeed * 0.1f);
            if (rainbowTime > 1.0f) rainbowTime = 0.0f;

            float r = sin(rainbowTime * 6.28318f) * 0.5f + 0.5f;
            float g = sin((rainbowTime + 0.33f) * 6.28318f) * 0.5f + 0.5f;
            float b = sin((rainbowTime + 0.66f) * 6.28318f) * 0.5f + 0.5f;
            fovColor = IM_COL32(r * 255, g * 255, b * 255, 255);
            break;
        }
        case ColorMode::Pulse: {
            static float pulseTime = 0.0f;
            pulseTime += ImGui::GetIO().DeltaTime * (g_Settings.aimbot.fovColorSpeed * 0.1f);
            if (pulseTime > 1.0f) pulseTime = 0.0f;

            float alpha = (sin(pulseTime * 6.28318f) * 0.5f + 0.5f);
            fovColor = IM_COL32(
                g_Settings.aimbot.fovColor.r * 255,
                g_Settings.aimbot.fovColor.g * 255,
                g_Settings.aimbot.fovColor.b * 255,
                alpha * 255
            );
            break;
        }
        case ColorMode::Static:
        default:
            fovColor = IM_COL32(
                g_Settings.aimbot.fovColor.r * 255,
                g_Settings.aimbot.fovColor.g * 255,
                g_Settings.aimbot.fovColor.b * 255,
                255
            );
            break;
        }

        ImGui::GetBackgroundDrawList()->AddCircle(
            { g_Settings.screen.width / 2, g_Settings.screen.height / 2 },
            fovRadius,
            fovColor
        );
    }

    void DrawCrosshair() {
        bool shouldDraw = g_Settings.crosshair.enabled;

        if (!shouldDraw && g_Settings.crosshair.forceSniperCrosshair
            && offset::dwLocalPlayerPawn && offset::m_bIsScoped) {
            uintptr_t localPawn = GameGlobals::GetLocalPawn(mem, client);
            if (localPawn) {
                bool isScoped = mem.Read<bool>(localPawn + offset::m_bIsScoped);
                if (!isScoped) {
                    uint16_t weaponId = GetCurrentWeaponIndex(mem, client, localPawn);
                    if (weaponId == 9 || weaponId == 40 || weaponId == 38 || weaponId == 11)
                        shouldDraw = true;
                }
            }
        }

        if (!shouldDraw)
            return;

        auto* drawList = ImGui::GetBackgroundDrawList();

        // Snap to integer pixels for perfect symmetry
        int cx = (int)roundf(g_Settings.screen.width / 2.0f);
        int cy = (int)roundf(g_Settings.screen.height / 2.0f);
        int size = (int)roundf(g_Settings.crosshair.length);
        int thick = (int)roundf(g_Settings.crosshair.thickness);
        if (thick < 1) thick = 1;

        ImU32 crosshairColor;

        switch (g_Settings.crosshair.crosshairColorMode) {
        case ColorMode::Rainbow: {
            static float rainbowTime = 0.0f;
            rainbowTime += ImGui::GetIO().DeltaTime * (g_Settings.crosshair.crosshairColorSpeed * 0.1f);
            if (rainbowTime > 1.0f) rainbowTime = 0.0f;

            float r = sin(rainbowTime * 6.28318f) * 0.5f + 0.5f;
            float g = sin((rainbowTime + 0.33f) * 6.28318f) * 0.5f + 0.5f;
            float b = sin((rainbowTime + 0.66f) * 6.28318f) * 0.5f + 0.5f;
            crosshairColor = IM_COL32(r * 255, g * 255, b * 255, 255);
            break;
        }
        case ColorMode::Pulse: {
            static float pulseTime = 0.0f;
            pulseTime += ImGui::GetIO().DeltaTime * (g_Settings.crosshair.crosshairColorSpeed * 0.1f);
            if (pulseTime > 1.0f) pulseTime = 0.0f;

            float alpha = (sin(pulseTime * 6.28318f) * 0.5f + 0.5f);
            crosshairColor = IM_COL32(
                g_Settings.crosshair.crosshairColor.r * 255,
                g_Settings.crosshair.crosshairColor.g * 255,
                g_Settings.crosshair.crosshairColor.b * 255,
                alpha * 255
            );
            break;
        }
        case ColorMode::Static:
        default:
            crosshairColor = IM_COL32(
                g_Settings.crosshair.crosshairColor.r * 255,
                g_Settings.crosshair.crosshairColor.g * 255,
                g_Settings.crosshair.crosshairColor.b * 255,
                255
            );
            break;
        }

        drawList->AddLine(
            ImVec2((float)(cx - size), (float)cy),
            ImVec2((float)(cx + size), (float)cy),
            crosshairColor, (float)thick
        );

        drawList->AddLine(
            ImVec2((float)cx, (float)(cy - size)),
            ImVec2((float)cx, (float)(cy + size)),
            crosshairColor, (float)thick
        );
    }
}

// ============================================================================
// INITIALIZATION
// ============================================================================
namespace Init {
    void LoadImages(ID3D11Device* device) {
        if (!g_ImageLoaded && device) {
            const auto& bytes = ImageData::GetImageBytes();
            g_ImageLoaded = g_ImageRenderer.LoadFromMemory(
                device, bytes.data(), bytes.size(),
                ImageData::IMAGE_WIDTH, ImageData::IMAGE_HEIGHT
            );
        }
    }

    void ImGuiSetup(HWND hwnd, ID3D11Device* device, ID3D11DeviceContext* context) {
        ImGui::CreateContext();
        ImGui::StyleColorsDark();
        ImGui_ImplWin32_Init(hwnd);
        ImGui_ImplDX11_Init(device, context);

        LoadImages(device);

        // DPI scaling (from SunSet Roblox)
        float main_scale = ImGui_ImplWin32_GetDpiScaleForMonitor(::MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));

        ImFontConfig cfg;
        cfg.FontDataOwnedByAtlas = false;
        ImGuiIO& io = ImGui::GetIO();

        static char iniPath[256];
        sprintf_s(iniPath, "%s\\imgui.ini", g_ConfigManager.GetConfigDirectory().c_str());
        io.IniFilename = iniPath;
        io.Fonts->Clear();

        // Load premium UI fonts (exact match to SunSet Roblox)
        ImFontConfig uiCfg;
        uiCfg.FontDataOwnedByAtlas = false;
        uiCfg.PixelSnapH = true;
        uiCfg.OversampleH = 2;
        uiCfg.OversampleV = 2;

        const float uiPx = 17.0f * main_scale;

        // Bold first (primary UI font)
        g_UiFont = io.Fonts->AddFontFromMemoryTTF(
            (void*)PlusJakartaSans_Bold, (int)PlusJakartaSans_Bold_size, uiPx, &uiCfg);

        if (!g_UiFont) {
            g_UiFont = io.Fonts->AddFontFromMemoryTTF(
                (void*)PlusJakartaSans_Regular, (int)PlusJakartaSans_Regular_size, uiPx, &uiCfg);
        }

        // Merge FontAwesome into the main UI font so Gui V2 icon glyphs render.
        {
            static const ImWchar icon_ranges[] = { 0xF000, 0xF8FF, 0 };
            ImFontConfig icon_cfg;
            icon_cfg.MergeMode = true;
            icon_cfg.PixelSnapH = true;
            icon_cfg.FontDataOwnedByAtlas = false;
            icon_cfg.GlyphMinAdvanceX = 13.0f;
            io.Fonts->AddFontFromMemoryTTF(
                (void*)kFASolidData, (int)kFASolidSize, 14.0f * main_scale,
                &icon_cfg, icon_ranges);
        }

        io.FontDefault = g_UiFont ? g_UiFont : io.FontDefault;

        // Strong / Bold variant for titles
        ImFontConfig strongCfg = uiCfg;
        strongCfg.RasterizerMultiply = 1.08f;
        g_UiFontBold = io.Fonts->AddFontFromMemoryTTF(
            (void*)PlusJakartaSans_Bold, (int)PlusJakartaSans_Bold_size, uiPx, &strongCfg);
        if (!g_UiFontBold) g_UiFontBold = g_UiFont;

        // Regular weight for subtitles / small text
        g_UiFontRegular = io.Fonts->AddFontFromMemoryTTF(
            (void*)PlusJakartaSans_Regular, (int)PlusJakartaSans_Regular_size, uiPx, &uiCfg);
        if (!g_UiFontRegular) g_UiFontRegular = g_UiFont;

        ArabicFont = io.Fonts->AddFontFromMemoryTTF(Arabic, Arabic_size, 15.0f * main_scale, &cfg);
        WeaponIconFont = io.Fonts->AddFontFromMemoryTTF(Icons, Icons_size, 19.0f * main_scale, &cfg);
        FontAwesome::EnsureLoaded();

        // Scale all style sizes by DPI
        ImGuiStyle& style = ImGui::GetStyle();
        style.ScaleAllSizes(main_scale);

        // Load saved theme (shared with SunSet Loader)
        Theme::LoadLastThemeOrDefault();
    }

    void FeatureThreads() {
        struct ThreadData {
            const char* name;
            void (*func)(Memory&, uintptr_t);
        };

        constexpr ThreadData threads[] = {
            {"Aimbot", HandleAimbot},
            {"TriggerBot", HandleTriggerBot},
            {"RCS", HandleRCS},
            {"SemiRage",    HandleSemiRage},
            {"NoFlash", HandleNoFlash},
            {"NoSmoke", NoSmokeESP},
            {"JumpThrow", HandleJumpThrow},
            {"FakeAngles", HandleFakeAngles},
            {"AutoAccept", AutoAcceptMatchByQueue},
            {"BHop", HandleBHop},
            {"GrenadePred", UpdateGrenadePrediction},
            {"SmokeTimer", UpdateSmokeTimers},
            {"Backtrack", HandleBacktrack},
            {"ViewModel", HandleViewModel},
            {"EdgeJump", HandleEdgeJump},
            {"QuickSwitch", HandleQuickSwitch},
            {"FastReload", HandleFastReload},
            {"AutoKnife", HandleAutoKnife},
            {"AutoZeus", HandleAutoZeus},
            {"AntiAFK", HandleAntiAFK},
            {"HitDetector", HitMarkers::HandleHitDetector},
            {"Stats", Stats_Thread},
        };

        for (const auto& t : threads) {
            printf("[DEBUG] Starting thread: %s\n", t.name);
            // Wrap in try/catch: an exception escaping a std::thread calls
            // std::terminate -> silent ExitProcess. Swallowing it here keeps
            // the rest of the cheat alive if one feature throws.
            std::thread([func = t.func, name = t.name]() {
                try {
                    func(mem, client);
                }
                catch (...) {
                    printf("[DEBUG] Thread %s terminated by unhandled exception\n", name);
                }
            }).detach();
            printf("[DEBUG] Thread %s started\n", t.name);
        }
        printf("[DEBUG] All threads started successfully\n");

        // Initialize game event manager (will use fallback if pattern scanning fails)
        if (client) {
            GameEvents::GameEventManager::GetInstance().Initialize(client);
        }

        // Discord RPC runs without memory access
        std::thread(DiscordRPC::Run).detach();
    }
}




// ============================================================================
// MAIN ENTRY POINT
// ============================================================================
INT APIENTRY WinMain(HINSTANCE instance, HINSTANCE, PSTR, INT cmdShow) {
    timeBeginPeriod(1);
    InstallCrashReasonHandlers();

    if (!GameMonitor::WaitForGame())
    {
#ifdef _DEBUG
        ShowCrashReason(L"Startup stopped because CS2 was not running.");
        return 0;
#else
        ExitProcess(0);
#endif
    }

    mem = Memory("cs2.exe");
    for (int i = 0; i < 30 && !client; i++) {
        client = mem.GetModuleAddress("client.dll");
        if (!client) Sleep(1000);
    }

    if (!client) {
#ifdef _DEBUG
        ShowCrashReason(L"Startup failed because client.dll was not found in cs2.exe.");
        return 1;
#else
        ExitProcess(0);
#endif
    }

    // Dumpear offsets localmente lo antes posible, antes de que los threads
    // de features empiecen a leer memoria.
    OffsetUpdater::UpdateOffsets();

    std::thread(GameMonitor::MonitorGameProcess).detach();

    // Local offline build: no server auth, no watcher process.
    Auth::Initialize();

    std::string auth_username = Auth::GetUsername();
    if (!auth_username.empty())
        g_watermark_username = auth_username;

    HWND hwnd = WindowManager::Create(instance);
    if (!hwnd)
    {
#ifdef _DEBUG
        ShowCrashReason(L"Window creation failed.");
        return 1;
#else
        ExitProcess(0);
#endif
    }

    // Apply stream-proof as early as possible (default ON in settings).
    StreamProof::Apply(hwnd, g_Settings.streamProof.enabled);

    D3DResources d3d;
    if (!d3d.Initialize(hwnd)) {
#ifdef _DEBUG
        ShowCrashReason(L"DirectX initialization failed.");
        DestroyWindow(hwnd);
        return 1;
#else
        ExitProcess(0);
#endif
    }

    g_gui_window = hwnd;
    g_device = d3d.device;
    g_device_context = d3d.context;
    g_swap_chain = d3d.swapChain;
    g_render_target = d3d.rtv;

    ShowWindow(hwnd, cmdShow);
    UpdateWindow(hwnd);

    Init::ImGuiSetup(hwnd, d3d.device, d3d.context);
    SpotifyOverlay::Initialize(d3d.device);
    EspPreview_Initialize(d3d.device);
    Chams_Initialize();
    vischeck::VisCheckManager::Get().Initialize();
    g_ui_scale = ImGui_ImplWin32_GetDpiScaleForMonitor(
        ::MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));

    if (!WriteLoaderStartupConfirmation()) {
#ifdef _DEBUG
        ShowCrashReason(L"External started, but failed to create the loader startup confirmation file: %TEMP%\\game2026log.bin.");
#endif
    }

    g_ConfigManager.RefreshConfigList();
    CloudConfig::SetConfigDirectory(g_ConfigManager.GetConfigDirectory());

    // Bind known feature pointers so checkbox keybinds work even before
    // their respective GUI tabs are opened.
    g_CheckboxKeybindRegistry.BindAllFeatures();

    // Sin offsets no arrancamos los threads de features (leerian direcciones nulas).
    if (OffsetUpdater::WasDownloaded())
        Init::FeatureThreads();
    g_cs2Hwnd = FindCS2Window();
    auto g_FrameStart = std::chrono::high_resolution_clock::now();

    bool running = true;
    int gameMissFrames = 0;
    while (running) {
        if (!GameMonitor::IsGameRunning()) {
            // Grace period: only exit after ~2s of consecutive misses so a
            // transient enumeration glitch can't shut the overlay down.
            if (++gameMissFrames > 120) {
                running = false;
                break;
            }
        }
        else {
            gameMissFrames = 0;
        }

        MSG msg;
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                running = false;
        }

        static bool insertPrev = false;
        static bool insertHandled = false;

        bool insertNow = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;

        if (insertNow && !insertPrev && !insertHandled) {
            insertHandled = true;
            g_AppState.guiActive = !g_AppState.guiActive;
            ImGui::GetIO().MouseDrawCursor = g_AppState.guiActive;
        }

        if (!insertNow) insertHandled = false;
        insertPrev = insertNow;

        if ((!g_cs2Hwnd || !IsWindow(g_cs2Hwnd)) && g_AppState.frameCount % 120 == 0)
            g_cs2Hwnd = FindCS2Window();

        HWND fg = GetForegroundWindow();
        const bool overlayFocused = (fg == hwnd);
        const bool cs2ProcessFocused = WindowBelongsToProcess(fg, static_cast<DWORD>(mem.GetProcessId()));
        bool cs2Focused = overlayFocused || cs2ProcessFocused || (g_cs2Hwnd && fg == g_cs2Hwnd);

        const bool isInteractive = (cs2Focused && g_AppState.guiActive) || g_AppState.welcomeActive;
        ImGui::GetIO().MouseDrawCursor = isInteractive;

        static bool wasCs2Focused = true;
        if (cs2Focused != wasCs2Focused) {
            wasCs2Focused = cs2Focused;
            SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 255, LWA_ALPHA);
        }

        WindowManager::ToggleTransparency(hwnd, !isInteractive);

        if (!running)
            break;

        g_AppState.UpdateFPS();

        // Sin offsets validos no leemos memoria ni dibujamos features:
        // el menu ya muestra la pantalla de error via DrawGuiV2Menu().
        const bool offsetsReady = OffsetUpdater::WasDownloaded();
        const bool featuresActive = cs2Focused && offsetsReady;

        int ping = 0;
        if (featuresActive) {
            uintptr_t localPlayerController = GameGlobals::GetLocalController(mem, client);
            if (localPlayerController)
                ping = mem.Read<int>(localPlayerController + offset::m_iPing);
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        // Apply global checkbox keybinds every frame, even when the menu is closed
        // or the feature's tab is not currently visible.
        g_CheckboxKeybindRegistry.ApplyAll();

        if (cs2Focused || g_AppState.welcomeActive) {
            DrawGuiV2Menu();
        }

        if (featuresActive) {
            RenderWatermark(ping, g_AppState.fps);
            RenderKeybindIndicator();
            if (SpotifyOverlay::g_enabled && (!g_AppState.guiActive || SpotifyOverlay::g_showInMenu))
                SpotifyOverlay::Render(mem, client);
            ESP(mem, client);
            DroppedWeaponESP(mem, client);
            RenderSpectatorList(mem, client);
            Radar::RevealEnemies(mem, client);
            HitMarkers::Render(mem, client);
            RenderGrenadePrediction(mem, client);
            RenderSmokeTimers(mem, client);
            RenderBacktrack(mem, client);
            Overlay::DrawAimbotFOV();
            Overlay::DrawCrosshair();
        }

        // Apply / refresh stream-proof state (responds to live toggle)
        StreamProof::Tick(hwnd);

        ImGui::Render();
        constexpr float clearColor[4] = { 0, 0, 0, 0 };
        d3d.context->OMSetRenderTargets(1, &d3d.rtv, nullptr);
        d3d.context->ClearRenderTargetView(d3d.rtv, clearColor);

        if (featuresActive) {
            Chams_RenderFrame(mem, client);
        }

        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        d3d.swapChain->Present(0, 0);

        {
            float targetFPS = g_Settings.misc.targetFPS;

            // Guardia: si el slider esta en 0 o en un valor invalido, no limitamos
            if (targetFPS >= 1.0f && targetFPS <= 2000.0f) {
                // Tiempo ideal que debe durar este frame
                auto targetDuration = std::chrono::duration<double>(1.0 / static_cast<double>(targetFPS));
                auto frameEnd = g_FrameStart + targetDuration;

                // Spin-wait: burn CPU hasta llegar al instante exacto
                while (std::chrono::high_resolution_clock::now() < frameEnd) {
                    YieldProcessor();
                }
            }
            g_FrameStart = std::chrono::high_resolution_clock::now();
        }

    }

    StopAutoAccept();
    Stats_Shutdown();

    std::this_thread::sleep_for(std::chrono::milliseconds(500));

    Chams_Shutdown();
    vischeck::VisCheckManager::Get().Shutdown();
    SpotifyOverlay::Shutdown();
    EspPreview_Shutdown();
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    g_ImageRenderer.Release();
    DestroyWindow(hwnd);
    UnregisterClassW(L"SunSet CS2", instance);

    return 0;
}
