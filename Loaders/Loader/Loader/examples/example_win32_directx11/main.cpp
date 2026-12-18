#define NOMINMAX
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <dwmapi.h>
#include <tchar.h>
#include <string>
#include <chrono>
#include <thread>
#include <mmsystem.h>
#include <tlhelp32.h>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "wbemuuid.lib")
#pragma comment(lib, "freetype.lib")

#include "imgui.h"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_dx11.h"
#include "resource.h"

#include "Helpers.h"

#include "animation_manager2.h"
#include "render/ImageLoader.h"
#include "dynamic_size/imgui_dynamic_size.h"
#include "menu/imgui_menu.h"
#include "menu/tab_table.h"
#include "tabs/tabs.h"
#include "render/image_bytes.h"
#include "imgui/animation/impl/messagebox.h"

// DirectX Globals
static ID3D11Device* g_pd3dDevice = nullptr;
static ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
static IDXGISwapChain* g_pSwapChain = nullptr;
static ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;
static UINT g_ResizeWidth = 0, g_ResizeHeight = 0;
HWND g_hWnd = nullptr;
static RECT rc;
static ImVec2 menu_size = ImVec2(860, 560);

bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static void EnforceSingleInstance()
{
    DWORD currentPid = GetCurrentProcessId();

    wchar_t currentPath[MAX_PATH] = {};
    GetModuleFileNameW(NULL, currentPath, MAX_PATH);
    const wchar_t* nameOnly = wcsrchr(currentPath, L'\\');
    nameOnly = nameOnly ? nameOnly + 1 : currentPath;

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;

    PROCESSENTRY32W pe = {};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe))
    {
        do
        {
            if (pe.th32ProcessID == currentPid) continue;
            if (_wcsicmp(pe.szExeFile, nameOnly) != 0) continue;

            HANDLE hProc = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
            if (hProc)
            {
                TerminateProcess(hProc, 0);
                CloseHandle(hProc);
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}

static void CleanupStartupBinaries()
{
    CleanupCheatAndWatcherBinaries();
}

void setup_imgui_style() {
	auto& style = ImGui::GetStyle();

	ImGui::StyleColorsDark();

	for (int i = 0; i < ImGuiCol_COUNT; i++) {
		const auto ei = static_cast<ImGuiCol_>(i);
		if (auto& col = style.Colors[i];
			ImGuiCol_ModalWindowDimBg != ei &&
			ImGuiCol_NavWindowingDimBg != ei &&
			(col.w < 1.00F || ImGuiCol_FrameBg == ei
				|| ImGuiCol_WindowBg == ei
				|| ImGuiCol_ChildBg == ei)) {
			constexpr float alpha = 0.8F;
			col.w *= alpha;
		}
	}

	style.ChildBorderSize  = 1.0F;
	style.FrameBorderSize  = 0.0F;
	style.PopupBorderSize  = 1.0F;
	style.WindowBorderSize = 1.0F;

	style.FrameRounding     = 10.0F;
	style.PopupRounding     = 10.0F;
	style.ChildRounding     = 3.F;
	style.GrabRounding      = 3.F;
	style.ScrollbarRounding = 3.F;
	style.TabRounding       = 3.F;
	style.WindowRounding    = 35.F;
	style.ItemSpacing = ImVec2(27, 30);
	style.ItemInnerSpacing = ImVec2(18, 16);
	style.ScrollbarSize = 8.f;

	// Sunset accent palette
	style.Colors[ImGuiCol_ButtonActive]   = ImVec4(1.00f, 0.52f, 0.12f, 1.00f);
	style.Colors[ImGuiCol_ButtonHovered]  = ImVec4(0.90f, 0.30f, 0.25f, 1.00f);
	style.Colors[ImGuiCol_SliderGrab]     = ImVec4(1.00f, 0.55f, 0.15f, 1.00f);
	style.Colors[ImGuiCol_SliderGrabActive]= ImVec4(0.95f, 0.35f, 0.20f, 1.00f);
	style.Colors[ImGuiCol_CheckMark]      = ImVec4(1.00f, 0.55f, 0.15f, 1.00f);
	style.Colors[ImGuiCol_Header]         = ImVec4(1.00f, 0.50f, 0.12f, 0.35f);
	style.Colors[ImGuiCol_HeaderHovered]  = ImVec4(1.00f, 0.50f, 0.12f, 0.55f);
	style.Colors[ImGuiCol_HeaderActive]   = ImVec4(1.00f, 0.45f, 0.10f, 0.75f);
	style.Colors[ImGuiCol_Tab]            = ImVec4(1.00f, 0.50f, 0.12f, 0.30f);
	style.Colors[ImGuiCol_TabHovered]     = ImVec4(1.00f, 0.50f, 0.12f, 0.60f);
	style.Colors[ImGuiCol_TabActive]      = ImVec4(1.00f, 0.50f, 0.12f, 0.80f);
	style.Colors[ImGuiCol_ScrollbarGrab]  = ImVec4(1.00f, 0.50f, 0.15f, 0.60f);
	style.Colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(1.00f, 0.55f, 0.15f, 0.80f);
	style.Colors[ImGuiCol_ScrollbarGrabActive]  = ImVec4(1.00f, 0.60f, 0.15f, 1.00f);
	style.Colors[ImGuiCol_PlotHistogram]  = ImVec4(1.00f, 0.50f, 0.15f, 1.00f);
	style.Colors[ImGuiCol_PlotHistogramHovered] = ImVec4(1.00f, 0.60f, 0.20f, 1.00f);
	style.Colors[ImGuiCol_TextSelectedBg] = ImVec4(1.00f, 0.50f, 0.12f, 0.35f);

	style.Alpha = 1.0F;
}

void move_window() {
	static bool is_dragging = false;
	static POINT drag_offset = { 0, 0 };

	if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
		// Only initiate window drag if no interactive widget (button, input, slider) is active
		if (!ImGui::IsAnyItemActive()) {
			is_dragging = true;
			POINT pt;
			GetCursorPos(&pt);
			RECT wrc;
			GetWindowRect(g_hWnd, &wrc);
			drag_offset.x = pt.x - wrc.left;
			drag_offset.y = pt.y - wrc.top;
		}
	}

	if (is_dragging) {
		if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
			POINT pt;
			GetCursorPos(&pt);
			SetWindowPos(g_hWnd, nullptr, pt.x - drag_offset.x, pt.y - drag_offset.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
		} else {
			is_dragging = false;
		}
	}
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
	timeBeginPeriod(1);
	InitializeCrashHandler();
	LogDebug("==================== SUNSET LOADER START ====================");
	LogDebugFormat("[WinMain] PID: %lu, TID: %lu", GetCurrentProcessId(), GetCurrentThreadId());

CleanupStartupBinaries();

WNDCLASSEXW wc;
	wc.cbSize = sizeof(WNDCLASSEXW);
	wc.style = CS_CLASSDC;
	wc.lpfnWndProc = WndProc;
	wc.cbClsExtra = 0;
	wc.cbWndExtra = 0;
	wc.hInstance = hInstance ? hInstance : GetModuleHandle(NULL);
	wc.hIcon = LoadIcon(GetModuleHandle(NULL), MAKEINTRESOURCE(LOGO));
	wc.hCursor = LoadCursor(0, IDC_ARROW);
	wc.hbrBackground = nullptr;
	wc.lpszMenuName = L"ImGui";
	wc.lpszClassName = L"SunSetLoader";
	wc.hIconSm = LoadIcon(GetModuleHandle(NULL), MAKEINTRESOURCE(LOGO));

	RegisterClassExW(&wc);

	HWND hwnd = CreateWindowExW(
		0, wc.lpszClassName, L"SunSet Loader",
		WS_POPUP,
		(GetSystemMetrics(SM_CXSCREEN) / 2) - ((int)menu_size.x / 2),
		(GetSystemMetrics(SM_CYSCREEN) / 2) - ((int)menu_size.y / 2),
		(int)menu_size.x - 5, (int)menu_size.y - 5,
		0, 0, wc.hInstance, 0);

	g_hWnd = hwnd;

	SetWindowRgn(hwnd, CreateRoundRectRgn(0, 0, (int)menu_size.x - 3, (int)menu_size.y - 3, 75, 75), false);

	MARGINS margins = { -1 };
	DwmExtendFrameIntoClientArea(hwnd, &margins);

	LogDebugFormat("[WinMain] Window created (hwnd=%p). Initializing Direct3D 11...", hwnd);

	if (!CreateDeviceD3D(hwnd)) {
		LogDebug("[WinMain] ERROR: CreateDeviceD3D failed!");
		CleanupDeviceD3D();
		UnregisterClassW(wc.lpszClassName, wc.hInstance);
		return 1;
	}

	ShowWindow(hwnd, SW_SHOWDEFAULT);
	UpdateWindow(hwnd);
	LogDebug("[WinMain] Window shown. Initializing ImGui...");

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	(void)io;

	image_device9 = g_pd3dDevice;

	ImGui::StyleColorsDark();
	setup_imgui_style();

	ImGui_ImplWin32_Init(hwnd);
	ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

	auto p_menu = plugin_systems::imgui_menu::create_instance(IMGUI_MENU_FLAGS_NO_LIST).lock();
	register_tabs(p_menu);

	bool done = false;
	while (!done) {
		MSG msg;
		while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
			TranslateMessage(&msg);
			DispatchMessage(&msg);
			if (msg.message == WM_QUIT)
				done = true;
		}
		if (done) break;

		if (!IsWindowVisible(hwnd)) {
			std::this_thread::sleep_for(std::chrono::milliseconds(50));
			continue;
		}

		ImguiDynamicSize::scale_imgui();
		ani_gui::next_animation_frame();

		ImGui_ImplDX11_NewFrame();
		ImGui_ImplWin32_NewFrame();
		ImGui::NewFrame();

		c_msgboxes msgbox;
		p_menu->render();
		move_window();

		msgbox.update();

		ImGui::Render();

		const float clear_color_with_alpha[4] = { 0, 0, 0, 0 };
		g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, NULL);
		g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color_with_alpha);
		ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

		g_pSwapChain->Present(1, 0);
	}

	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();

	CleanupDeviceD3D();
	DestroyWindow(hwnd);
	UnregisterClassW(wc.lpszClassName, wc.hInstance);

	return 0;
}

int main(int argc, char** argv) {
	return WinMain(GetModuleHandle(NULL), NULL, GetCommandLineA(), SW_SHOW);
}

bool CreateDeviceD3D(HWND hWnd) {
	DXGI_SWAP_CHAIN_DESC sd;
	ZeroMemory(&sd, sizeof(sd));
	sd.BufferCount = 2;
	sd.BufferDesc.Width = 0;
	sd.BufferDesc.Height = 0;
	sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	sd.BufferDesc.RefreshRate.Numerator = 60;
	sd.BufferDesc.RefreshRate.Denominator = 1;
	sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
	sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	sd.OutputWindow = hWnd;
	sd.SampleDesc.Count = 1;
	sd.SampleDesc.Quality = 0;
	sd.Windowed = TRUE;
	sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

	UINT createDeviceFlags = 0;
	D3D_FEATURE_LEVEL featureLevel;
	const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
	HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
	if (res == DXGI_ERROR_UNSUPPORTED)
		res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
	if (res != S_OK)
		return false;

	CreateRenderTarget();
	return true;
}

void CleanupDeviceD3D() {
	CleanupRenderTarget();
	if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
	if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
	if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void CreateRenderTarget() {
	ID3D11Texture2D* pBackBuffer;
	g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
	g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
	pBackBuffer->Release();
}

void CleanupRenderTarget() {
	if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
	if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
		return true;

	switch (msg) {
	case WM_SIZE:
		if (g_pd3dDevice != nullptr && wParam != SIZE_MINIMIZED) {
			CleanupRenderTarget();
			g_pSwapChain->ResizeBuffers(0, (UINT)LOWORD(lParam), (UINT)HIWORD(lParam), DXGI_FORMAT_UNKNOWN, 0);
			CreateRenderTarget();
		}
		return 0;
	case WM_SYSCOMMAND:
		if ((wParam & 0xfff0) == SC_KEYMENU)
			return 0;
		break;
	case WM_CLOSE:
		ShowWindow(hWnd, SW_HIDE);
		CleanupCheatAndWatcherBinaries();
		TerminateProcess(GetCurrentProcess(), 0);
		return 0;
	case WM_DESTROY:
		ShowWindow(hWnd, SW_HIDE);
		CleanupCheatAndWatcherBinaries();
		TerminateProcess(GetCurrentProcess(), 0);
		return 0;
	}
	return DefWindowProcW(hWnd, msg, wParam, lParam);
}
