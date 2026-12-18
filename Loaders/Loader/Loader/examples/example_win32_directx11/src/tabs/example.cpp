//
// SunSet Loader - GUI Implementation
//

#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <d3d11.h>
#include <Windows.h>

#include "imgui.h"
#include "tabs.h"
#include "widgets/product.h"
#include "render/hexagon.h"
#include "render/blur.hpp"
#include "imgui/animation/impl/cubic_bezier.h"
#include "imgui/animation/impl/linear.h"
#include "imgui/animation/impl/linear_with_target.h"
#include "menu/tab_table.h"
#include "fonts/icomoon_font.h" 
#include "imgui/animation/impl/messagebox.h"
#include "fonts/icomoon_icons.h"
#include "render/image_bytes.h"
#include "render/cs2_image_bytes.h"
#include "render/logo_image_bytes.h"
#include "dynamic_size/dyn_im_vec2.h"
#include "menu/imgui_menu.h"
#include "widgets/centered_text.h"
#include "widgets/colored_text.h"
#include "widgets/diagram.h"
#include "render/ImageLoader.h"
#include "imgui/animation/impl/injection_notif.h"

#include "Helpers.h"
#include <ShlObj.h>
#include <tlhelp32.h>
#include <Shlwapi.h>
#include <fstream>
#include <filesystem>
#pragma comment(lib, "shlwapi.lib")

extern HWND g_hWnd;

static void HideLoaderWindow() {
	if (g_hWnd && IsWindow(g_hWnd)) {
		ShowWindowAsync(g_hWnd, SW_HIDE);
		ShowWindow(g_hWnd, SW_HIDE);
		SetWindowPos(g_hWnd, nullptr, -32000, -32000, 0, 0, SWP_HIDEWINDOW | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
	}
}

static void ShowLoaderWindow() {
	if (g_hWnd && IsWindow(g_hWnd)) {
		int screenW = GetSystemMetrics(SM_CXSCREEN);
		int screenH = GetSystemMetrics(SM_CYSCREEN);
		int posX = (screenW / 2) - 430;
		int posY = (screenH / 2) - 280;
		SetWindowPos(g_hWnd, nullptr, posX, posY, 0, 0, SWP_SHOWWINDOW | SWP_NOSIZE | SWP_NOZORDER);
		ShowWindow(g_hWnd, SW_SHOW);
		ShowWindowAsync(g_hWnd, SW_SHOW);
		UpdateWindow(g_hWnd);
	}
}

static std::thread g_InjectionThread;

static int current_product_id = 0;
static int current_package_id = 3; // CS2 External

static std::atomic<int> g_user_injections{ 0 };

static void SetUserInjections(int count) {
	g_user_injections.store(count);
}

static void IncrementUserInjections() {
	g_user_injections.fetch_add(1);
}

static ID3D11ShaderResourceView* cs2_pic = nullptr;
static ID3D11ShaderResourceView* cs2_alt_pic = nullptr;
static ID3D11ShaderResourceView* cs2_pic_gray = nullptr;
static ID3D11ShaderResourceView* inject_pics[5] = { nullptr };
static int inject_pics_count = 0;
static ID3D11ShaderResourceView* media_pic = nullptr;
static ID3D11ShaderResourceView* logo_pic = nullptr;
static int mini_selected = 0;

static INJECT_STATUSES g_inject_status_internal = NONE;
static INJECT_STATUSES g_inject_status_external = NONE;
static INJECT_STATUSES g_inject_status = NONE;

static void ResetInjectionState() {
	g_inject_status_internal = NONE;
	g_inject_status_external = NONE;
	g_inject_status = NONE;
	g_LaunchProgress.Reset();
}

void ScrollWhenDraggingOnVoid(const ImVec2& delta)
{
	ImGuiContext& g = *ImGui::GetCurrentContext();
	ImGuiWindow* window = g.CurrentWindow;
	bool held = window->Rect().Contains(ImGui::GetMousePos()) && ImGui::IsMouseDown(ImGuiMouseButton_Left);
	ImGuiID id = window->GetID("##scrolldraggingoverlay");
	ImGui::KeepAliveID(id);

	if (held) {
		if (delta.x != 0.0f)
			ImGui::SetScrollX(window, window->Scroll.x + delta.x);
		if (delta.y != 0.0f)
			ImGui::SetScrollY(window, window->Scroll.y + delta.y);
	}
}

static struct inject_info {
	bool injection;
	int status;
	ImTextureID current_image;
	const char* product_name;
	const char* work_state;
};

struct loader_anim_state {
	float shapes_delta;
	float text_delta;
	float description_delta;
	float logotype_delta[2];
};

struct product_anim_state {
	float shapes_delta;
	float text_delta;
	float description_delta;
	float logotype_delta[2];
};

const char* text_description[] = {
	"SunSet - free & open source software.",
	"Local-first, no accounts, no telemetry.",
	"Counter-Strike 2 external cheat.",
	"Join our Discord & YouTube community."
};

void draw_shapes() {
	static bool images_init = false;

	ImRect info_rect(ImVec2(ImGui::GetWindowPos().x + 1, ImGui::GetWindowPos().y + 1), ImGui::GetWindowPos() + ImVec2(0, ImGui::GetWindowSize().y) + DynImVec2(390, -10.f));

	static ID3D11ShaderResourceView* auth_pic = nullptr;

	static std::map<ImGuiID, loader_anim_state> anim;
	auto it_anim = anim.find(ImGui::GetID("panel"));

	if (it_anim == anim.end())
	{
		anim.insert({ ImGui::GetID("panel"), loader_anim_state() });
		it_anim = anim.find(ImGui::GetID("panel"));
	}

	if (!images_init && image_device9) {
		static ImageLoader auth_img(image_device9, auth_image, sizeof(auth_image));
		auth_pic = auth_img.image();

		static ImageLoader cs2_img(image_device9, cs2_new_image, sizeof(cs2_new_image));
		cs2_pic = cs2_img.image();
		static ImageLoader cs2_gray_img(image_device9, cs2_new_image, sizeof(cs2_new_image), true);
		cs2_pic_gray = cs2_gray_img.image();

		static ImageLoader cs2_alt_img(image_device9, cs2_image, sizeof(cs2_image));
		cs2_alt_pic = cs2_alt_img.image();

		static ImageLoader logo_img_loader(image_device9, sunset_logo_image, sunset_logo_image_size);
		logo_pic = logo_img_loader.image();

		media_pic = cs2_pic ? cs2_pic : auth_pic;

		images_init = true;
	}

	static DWORD dwTickStart = GetTickCount();

	if (GetTickCount() - dwTickStart > 1350)
		it_anim->second.shapes_delta = ImLerp(it_anim->second.shapes_delta, 35.f, ImGui::GetIO().DeltaTime * 3.f);

	if (GetTickCount() - dwTickStart > 1500)
	{
		it_anim->second.text_delta = ImLerp(it_anim->second.text_delta, 35.f, ImGui::GetIO().DeltaTime * 3.f);

		if (GetTickCount() - dwTickStart > 1500)
			it_anim->second.logotype_delta[0] = ImLerp(it_anim->second.logotype_delta[0], 35.f, ImGui::GetIO().DeltaTime * 2.f);

		if (GetTickCount() - dwTickStart > 1900)
			it_anim->second.description_delta = ImLerp(it_anim->second.description_delta, 35.f, ImGui::GetIO().DeltaTime * 2.f);

		if (GetTickCount() - dwTickStart > 2200)
			it_anim->second.logotype_delta[1] = ImLerp(it_anim->second.logotype_delta[1], 35.f, ImGui::GetIO().DeltaTime * 2.5f);
	}

	ImGui::PushStyleVar(ImGuiStyleVar_Alpha, it_anim->second.shapes_delta / 35.f);

	ImGui::GetWindowDrawList()->AddRectFilled(info_rect.Min, info_rect.Max, ImGui::GetColorU32(ImGuiCol_TitleBg), ImGui::GetStyle().WindowRounding);
	ImGui::GetWindowDrawList()->AddImageRounded(auth_pic, info_rect.Min, info_rect.Max, ImVec2(0, 0), ImVec2(1, 1), ImColor(1.f, 1.f, 1.f, ImGui::GetStyle().Alpha), ImGui::GetStyle().WindowRounding);
	ImGui::GetWindowDrawList()->AddRectFilled(info_rect.Max - ImVec2(info_rect.GetSize().x, info_rect.GetSize().y / 2.48f), info_rect.Max, ImGui::GetColorU32(ImGuiCol_TitleBg), ImGui::GetStyle().WindowRounding, ImDrawFlags_RoundCornersBottom);
	ImGui::GetWindowDrawList()->AddRectFilled(info_rect.Min, info_rect.Max, ImColor(0.109f, 0.109f, 0.121f, 0.75f * ImGui::GetStyle().Alpha),
		ImGui::GetStyle().WindowRounding);

	ImGui::GetWindowDrawList()->AddRectFilledMultiColor(info_rect.Min,
		info_rect.Max - ImVec2(0, info_rect.GetSize().y / 2.48f),
		GetColorWithAlpha(ImGui::GetColorU32(ImGuiCol_TitleBg), 0.f),
		GetColorWithAlpha(ImGui::GetColorU32(ImGuiCol_TitleBg), 0.f),
		ImGui::GetColorU32(ImGuiCol_TitleBg),
		ImGui::GetColorU32(ImGuiCol_TitleBg));

	ImGui::PopStyleVar();

	ImGui::BeginChild("Panel", DynImVec2(390, 525), 0, ImGuiWindowFlags_NoScrollbar);
	ImGui::PushFont(ImguiDynamicSize::bold_fonts[9]);

	ImGui::PushStyleVar(ImGuiStyleVar_Alpha, it_anim->second.text_delta / 35.f);
	{
		const int vtx_idx_3 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
		ImGui::SetCursorPosY(DynImVec2(28, 0).x + (DynImVec2(35.f, 0).x - it_anim->second.text_delta));
		ImGui::CenteredText("Play by your own");

		ImGui::SetCursorPosY(DynImVec2(75, 0).x + (DynImVec2(35.f, 0).x - it_anim->second.text_delta));
		ImGui::CenteredText("rules");
		const int vtx_idx_4 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
		ImGui::ShadeVertsLinearColorGradientKeepAlpha(ImGui::GetWindowDrawList(), vtx_idx_3, vtx_idx_4, info_rect.Min + ImVec2(35, 25), info_rect.Max - ImVec2(25, 405), ImGui::GetColorU32(ImGuiCol_ButtonActive), ImGui::GetColorU32(ImGuiCol_ButtonHovered));
		ImGui::PopFont();

	}
	ImGui::PopStyleVar();

	ImGui::BeginGroup();
	ImGui::SetCursorPosY(DynImVec2(152, 0).x + (35.f - it_anim->second.description_delta));
	ImGui::PushStyleVar(ImGuiStyleVar_Alpha, it_anim->second.description_delta / 35.f);
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 3));
	ImGui::PushFont(ImguiDynamicSize::regular_fonts[3]);
	for (int i = 0; i < IM_ARRAYSIZE(text_description); i++) {
		ImGui::CenteredText(text_description[i]);
	}
	ImGui::EndGroup();
	ImGui::PopFont();

	ImGui::PushClipRect(info_rect.Min, info_rect.Max, true);
	ImGui::GetWindowDrawList()->AddShadowCircle(info_rect.GetCenter(), 15.f, GetColorWithAlpha(ImGui::GetColorU32(ImGuiCol_ButtonActive), 0.6f - (1.f - ImGui::GetStyle().Alpha)), 700.f, ImVec2(0, 0), 0, 360);
	ImGui::PopClipRect();

	ImGui::SetCursorPos(ImGui::GetCursorPos() + ImVec2(20, 30));
	ImGui::PushFont(ImguiDynamicSize::bold_fonts[3]);
	ImGui::CenteredText("Features");
	ImGui::PopFont();
	ImGui::PushFont(ImguiDynamicSize::regular_fonts[2]);
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 4));
	ImGui::CenteredText("- ESP, Aimbot & Visuals");
	ImGui::CenteredText("- Fully local & offline");
	ImGui::CenteredText("- Free & open source");
	ImGui::PopStyleVar();
	ImGui::PopFont();

	ImGui::PopStyleVar(2);
	ImGui::EndChild();

	ImGui::PushFont(ImguiDynamicSize::bold_fonts[8]);

	ImGui::GetWindowDrawList()->AddText(ImGui::GetWindowPos() + DynImVec2(440 - (35.f - it_anim->second.logotype_delta[0]), 35), ImColor(1.f, 1.f, 1.f, it_anim->second.logotype_delta[0] / 35.f), "Welcome to");

	const int vtx_idx_1 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
	ImGui::GetWindowDrawList()->AddText(ImGui::GetWindowPos() + DynImVec2(440 + (35.f - it_anim->second.logotype_delta[1]), 35 + ImGui::CalcTextSize("Welcome to").y), ImColor(1.f, 1.f, 1.f, it_anim->second.logotype_delta[1] / 35.f), "SunSet");
	const int vtx_idx_2 = ImGui::GetWindowDrawList()->VtxBuffer.Size;

	ImGui::ShadeVertsLinearColorGradientKeepAlpha(ImGui::GetWindowDrawList(),
		vtx_idx_1,
		vtx_idx_2,
		ImGui::GetWindowPos() +
		DynImVec2(440, 35 + ImGui::CalcTextSize("Welcome to").y),
		ImGui::GetWindowPos() +
		DynImVec2(440, 35 + ImGui::CalcTextSize("Welcome to").y) +
		ImGui::CalcTextSize("SunSet"),
		GetColorWithAlpha(ImGui::GetColorU32(ImGuiCol_ButtonActive), it_anim->second.logotype_delta[1] / 35.f),
		GetColorWithAlpha(ImGui::GetColorU32(ImGuiCol_ButtonHovered), it_anim->second.logotype_delta[1] / 35.f));

	ImGui::PopFont();

	ImGui::SetCursorPos(ImVec2(DynImVec2(440.f, 0).x, DynImVec2(170.f, 0).x + (DynImVec2(35.f, 0).x - it_anim->second.logotype_delta[1]) * 3));
	ImGui::PushStyleVar(ImGuiStyleVar_Alpha, it_anim->second.logotype_delta[1] / 35.f);
}

auto p_menu = plugin_systems::imgui_menu::create_instance(IMGUI_MENU_FLAGS_NO_LIST).lock();

namespace tabs {
void auth() {
	draw_shapes();

	ImGui::SetCursorPos(DynImVec2(470.f, 230.f));
	ImGui::PushFont(ImguiDynamicSize::bold_fonts[8]);
	ImGui::ColoredText("#FFFFFFCounter-Strike 2");
	ImGui::PopFont();

	ImGui::SetCursorPos(DynImVec2(470.f, 275.f));
	ImGui::ColoredText("#727287External - Free & Open Source");

	if (logo_pic) {
		ImGui::SetCursorPos(DynImVec2(632.f, 40.f));
		ImGui::Image(logo_pic, DynImVec2(140, 134));
	}

	ImGui::SetCursorPos(DynImVec2(470.f, 345.f));
	if (ImGui::Button("Start" ICON_RIGHT_LINE_1, DynImVec2(350, 60))) {
		plugin_systems::imgui_menu::get_instance().lock()->set_current_tab(g_tabs->at(TAB_ID_PRODUCT));
	}

	ImGui::SetCursorPos(DynImVec2(470.f, 425.f));
	if (ImGui::Button("Discord", DynImVec2(161, 45))) {
		ShellExecuteA(nullptr, "open", "https://discord.gg/cFv8GGywkw", nullptr, nullptr, SW_SHOWNORMAL);
	}
	ImGui::SameLine();
	if (ImGui::Button("YouTube", DynImVec2(162, 45))) {
		ShellExecuteA(nullptr, "open", "https://www.youtube.com/@TagliaficoHvH123", nullptr, nullptr, SW_SHOWNORMAL);
	}
}

void ZoomImageExample(ID3D11ShaderResourceView* inject_pic) {
	if (!inject_pic) return;
	ImGuiIO& io = ImGui::GetIO();
	ImGuiViewport* viewport = ImGui::GetMainViewport();

	const ImVec2 top_left(100, 95);
	const ImVec2 bottom_right = viewport->Size - ImVec2(100, 95);
	const ImRect zoom_bb(top_left, bottom_right);

	static float zoom_factor = 1.0f;
	const float zoom_speed = 0.15f;

	zoom_factor += io.MouseWheel * zoom_speed;
	zoom_factor = ImClamp(zoom_factor, 0.3f, 10.0f);

	ImVec2 mouse_pos = ImGui::GetMousePos();

	float image_width = bottom_right.x - top_left.x;
	float image_height = bottom_right.y - top_left.y;

	float center_x = (ImClamp((int)mouse_pos.x, 100, 760) - top_left.x) / image_width;
	float center_y = (ImClamp((int)mouse_pos.y, 95, 455) - top_left.y) / image_height;

	float uv_min_x = center_x * (1.0f - 1.0f / zoom_factor);
	float uv_min_y = center_y * (1.0f - 1.0f / zoom_factor);
	float uv_max_x = uv_min_x + 1.0f / zoom_factor;
	float uv_max_y = uv_min_y + 1.0f / zoom_factor;

	static float smth_zoom[4] = { uv_min_x, uv_min_y, uv_max_x, uv_max_y };

	smth_zoom[0] = ImLerp(smth_zoom[0], uv_min_x, ImGui::GetIO().DeltaTime * 10.f);
	smth_zoom[1] = ImLerp(smth_zoom[1], uv_min_y, ImGui::GetIO().DeltaTime * 10.f);
	smth_zoom[2] = ImLerp(smth_zoom[2], uv_max_x, ImGui::GetIO().DeltaTime * 10.f);
	smth_zoom[3] = ImLerp(smth_zoom[3], uv_max_y, ImGui::GetIO().DeltaTime * 10.f);

	ImGui::GetForegroundDrawList()->AddImageRounded(
		inject_pic,
		top_left,
		bottom_right,
		ImVec2(ImClamp(smth_zoom[0], 0.f, 1.f), ImClamp(smth_zoom[1], 0.f, 1.f)),
		ImVec2(ImClamp(smth_zoom[2], 0.f, 1.f), ImClamp(smth_zoom[3], 0.f, 1.f)),
		ImColor(1.f, 1.f, 1.f, ImGui::GetStyle().Alpha),
		ImGui::GetStyle().FrameRounding
	);
}

static inject_info info;
static bool inject_init = false;

void products() {
	ImGui::BeginChild("Logotype", ImVec2(ImGui::GetContentRegionAvail().x, DynImVec2(85, 0).x), 0, ImGuiWindowFlags_NoScrollbar);
	{
		ImVec2 logo_size = DynImVec2(70, 70);
		if (logo_pic)
			ImGui::Image(logo_pic, logo_size);
		else
			ImGui::Dummy(logo_size);

		ImGui::SameLine();

		ImGui::PushFont(ImguiDynamicSize::bold_fonts[8]);

		const int vtx_idx_1 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
		ImGui::GetWindowDrawList()->AddText(ImGui::GetCursorScreenPos() + ImVec2(0, 10), ImColor(1.f, 1.f, 1.f, 1.f), "SunSet");
		const int vtx_idx_2 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
		ImGui::ShadeVertsLinearColorGradientKeepAlpha(ImGui::GetWindowDrawList(), vtx_idx_1, vtx_idx_2, ImGui::GetCursorScreenPos() + ImVec2(0, 13), ImGui::GetCursorScreenPos() + ImVec2(0, 13) + ImGui::CalcTextSize("SunSet"), ImGui::GetColorU32(ImGuiCol_ButtonActive), ImGui::GetColorU32(ImGuiCol_ButtonHovered));

		ImGui::PopFont();
		ImGui::GetWindowDrawList()->AddText(ImGui::GetCursorScreenPos() + ImVec2(0, 41), ImColor(114, 114, 135), "Loader v2.0 - Free & Open Source");

	} ImGui::EndChild();

	ImGui::SetCursorPos(ImGui::GetCursorPos() - ImVec2(0, ImGui::GetStyle().ItemSpacing.y));

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(20, 20));
	ImGui::BeginChild("Products", ImVec2(0, 0), 0, ImGuiWindowFlags_NoScrollbar);
	{
		auto cs2_st = std::pair<int, const char*>{ 0, "Local" };

		// Counter-Strike 2 External (local payload)
		if (ImGui::Product("Counter-Strike 2 External", cs2_pic, cs2_st.first, nullptr, "Local build", "SunSet", cs2_st.second, true, cs2_pic_gray)) {
			ResetInjectionState();
			info.product_name = "Counter-Strike 2 External";
			info.work_state = cs2_st.second;
			info.status = cs2_st.first;
			current_product_id = 0;
			current_package_id = 3;
			mini_selected = 0;
			media_pic = cs2_pic;
			plugin_systems::imgui_menu::get_instance().lock()->set_current_tab(g_tabs->at(TAB_ID_INJECT));
		}
	} ImGui::EndChild();
	ImGui::PopStyleVar(2);
}

static void LaunchCS2External(INJECT_STATUSES& status) {
	status = INJECTION;
	g_LaunchProgress.Set(0.05f, "Preparing payload...");
	LogDebug("[LaunchCS2External] Launch requested (local payload).");

	if (g_InjectionThread.joinable()) {
		LogDebug("[LaunchCS2External] Detaching previous thread...");
		g_InjectionThread.detach();
	}

	g_InjectionThread = std::thread([&status]() {
		try {
			LogDebug("[LaunchCS2External] Launch thread started.");

			wchar_t loaderPathW[MAX_PATH] = {};
			GetModuleFileNameW(NULL, loaderPathW, MAX_PATH);
			std::wstring payloadDir = std::filesystem::path(loaderPathW).parent_path() / L"payload";
			std::wstring cheatPathW = payloadDir + L"\\SunSetCS2.exe";

			std::error_code ec;
			if (!std::filesystem::exists(cheatPathW, ec)) {
				LogDebug("[LaunchCS2External] ERROR: payload\\SunSetCS2.exe not found!");
				g_LaunchProgress.Set(0.0f, "Payload not found");
				status = FAILED;
				return;
			}

			char tempPath[MAX_PATH];
			GetTempPathA(MAX_PATH, tempPath);
			std::string logFilePath = std::string(tempPath) + "game2026log.bin";
			SetFileAttributesA(logFilePath.c_str(), FILE_ATTRIBUTE_NORMAL);
			DeleteFileA(logFilePath.c_str());

			g_LaunchProgress.Set(0.15f, "Waiting for CS2...");
			LogDebug("[LaunchCS2External] Searching for cs2.exe...");
			DWORD gamePid = FindProcessId(L"cs2.exe");
			if (gamePid == 0) {
				LogDebug("[LaunchCS2External] cs2.exe not running. Launching steam://run/730...");
				ShellExecuteA(nullptr, "open", "steam://run/730", nullptr, nullptr, SW_SHOWNORMAL);
				for (int attempts = 0; attempts < 180; ++attempts) {
					gamePid = FindProcessId(L"cs2.exe");
					if (gamePid != 0) break;
					Sleep(1000);
				}
			}

			if (gamePid == 0) {
				LogDebug("[LaunchCS2External] ERROR: cs2.exe not found after timeout!");
				g_LaunchProgress.Set(0.0f, "CS2 not found, closing...");
				Sleep(1000);
				if (g_hWnd && IsWindow(g_hWnd)) {
					DestroyWindow(g_hWnd);
				}
				TerminateProcess(GetCurrentProcess(), 0);
				return;
			}
			LogDebugFormat("[LaunchCS2External] cs2.exe detected with PID: %lu. Waiting before launch...", gamePid);

			for (int sec = 10; sec > 0; --sec) {
				float p = 0.30f + (10 - sec) * (0.05f / 10.0f);
				char buf[64];
				snprintf(buf, sizeof(buf), "Loading CS2 (%ds)...", sec);
				g_LaunchProgress.Set(p, buf);
				Sleep(1000);
			}

			g_LaunchProgress.Set(0.85f, "Starting cheat...");
			LogDebugFormat("[LaunchCS2External] Launching '%ls'...", cheatPathW.c_str());

			SHELLEXECUTEINFOW sei = { sizeof(sei) };
			sei.lpVerb = L"runas";
			sei.lpFile = cheatPathW.c_str();
			sei.lpDirectory = payloadDir.c_str();
			sei.nShow = SW_SHOWNORMAL;
			sei.fMask = SEE_MASK_NOCLOSEPROCESS;

			if (!ShellExecuteExW(&sei)) {
				DWORD err = GetLastError();
				LogDebugFormat("[LaunchCS2External] ERROR: ShellExecuteExW failed! GetLastError=%lu", err);
				g_LaunchProgress.Set(0.0f, "Launch failed, closing...");
				Sleep(1000);
				if (g_hWnd && IsWindow(g_hWnd)) {
					DestroyWindow(g_hWnd);
				}
				TerminateProcess(GetCurrentProcess(), 0);
				return;
			}
			LogDebugFormat("[LaunchCS2External] Cheat process created: hProcess=%p. Waiting for game2026log.bin...", sei.hProcess);

			HANDLE hCheat = sei.hProcess;

			g_LaunchProgress.Set(0.92f, "Verifying binaries...");
			bool readyLog = false;
			for (int attempts = 0; attempts < 90; ++attempts) {
				std::ifstream logFile(logFilePath, std::ios::binary);
				if (logFile.good()) {
					logFile.close();
					readyLog = true;
					break;
				}
				Sleep(1000);
			}

			if (!readyLog) {
				LogDebug("[LaunchCS2External] ERROR: game2026log.bin timed out! Terminating...");
				if (hCheat) { TerminateProcess(hCheat, 0); CloseHandle(hCheat); }
				g_LaunchProgress.Set(0.0f, "Verification timed out, closing...");
				Sleep(1000);
				if (g_hWnd && IsWindow(g_hWnd)) {
					DestroyWindow(g_hWnd);
				}
				TerminateProcess(GetCurrentProcess(), 0);
				return;
			}
			LogDebug("[LaunchCS2External] game2026log.bin found. Verifying XOR content...");

			std::ifstream logFile(logFilePath, std::ios::binary);
			std::vector<char> fileContent((std::istreambuf_iterator<char>(logFile)), std::istreambuf_iterator<char>());
			logFile.close();

			std::string key = "InferniumSecretKeyDesLoadertoCheats_builds_canbechangedalways_221211121115446823115451025498ifloaderthesame";
			bool encryptedCheck = false;
			if (!fileContent.empty()) {
				std::string decrypted(fileContent.size(), '\0');
				for (size_t i = 0; i < fileContent.size(); ++i)
					decrypted[i] = fileContent[i] ^ key[i % key.size()];
				LogDebugFormat("[LaunchCS2External] Decrypted log string: '%s'", decrypted.c_str());
				if (decrypted == "cs2") {
					encryptedCheck = true;
				}
			}

			if (encryptedCheck) {
				IncrementUserInjections();
				g_LaunchProgress.Set(1.0f, "Ready!");
				status = SUCCES;
				LogDebug("[LaunchCS2External] Launch marked as SUCCESS!");
			}
			else {
				LogDebug("[LaunchCS2External] Verification failed, terminating...");
				if (hCheat) { TerminateProcess(hCheat, 0); CloseHandle(hCheat); }
				g_LaunchProgress.Set(0.0f, "Verification failed, closing...");
				Sleep(1000);
				if (g_hWnd && IsWindow(g_hWnd)) {
					DestroyWindow(g_hWnd);
				}
				TerminateProcess(GetCurrentProcess(), 0);
				return;
			}

			if (hCheat) CloseHandle(hCheat);

			// Give UI 1.5s to display the green success checkmark to the user
			Sleep(1500);

			// Hide the loader window completely into the background
			HideLoaderWindow();

			// Wait in the background until cs2.exe closes
			while (FindProcessId(L"cs2.exe") != 0) Sleep(2000);

			if (g_hWnd && IsWindow(g_hWnd)) {
				DestroyWindow(g_hWnd);
			}
			TerminateProcess(GetCurrentProcess(), 0);
		}
		catch (const std::exception& e) {
			LogDebugFormat("[LaunchCS2External] EXCEPTION: %s", e.what());
			g_LaunchProgress.Set(0.0f, "Error");
			status = FAILED;
			ShowLoaderWindow();
		}
		catch (...) {
			LogDebug("[LaunchCS2External] UNKNOWN EXCEPTION caught in launch thread!");
			g_LaunchProgress.Set(0.0f, "Error");
			status = FAILED;
			ShowLoaderWindow();
		}
	});
}

void inject() {
	ImRect info_rect(ImVec2(ImGui::GetWindowPos().x + 1, ImGui::GetWindowPos().y + 1), ImGui::GetWindowPos() + ImVec2(0, ImGui::GetWindowSize().y) + DynImVec2(390, -10.f));

	inject_pics[0] = cs2_pic;
	inject_pics[1] = (cs2_alt_pic && cs2_alt_pic != cs2_pic) ? cs2_alt_pic : cs2_pic;
	inject_pics_count = (cs2_alt_pic && cs2_alt_pic != cs2_pic) ? 2 : 1;
	media_pic = cs2_pic;

	if (mini_selected < 0 || mini_selected >= inject_pics_count) {
		mini_selected = 0;
	}

	static std::map<ImGuiID, loader_anim_state> anim;
	auto it_anim = anim.find(ImGui::GetID("product_panel"));

	if (it_anim == anim.end())
	{
		anim.insert({ ImGui::GetID("product_panel"), loader_anim_state() });
		it_anim = anim.find(ImGui::GetID("product_panel"));
	}

	static DWORD dwTickStart = GetTickCount();

	if (GetTickCount() - dwTickStart > 950)
		it_anim->second.shapes_delta = ImLerp(it_anim->second.shapes_delta, 35.f, ImGui::GetIO().DeltaTime * 3.5f);

	if (GetTickCount() - dwTickStart > 1000) {
		it_anim->second.text_delta = ImLerp(it_anim->second.text_delta, 35.f, ImGui::GetIO().DeltaTime * 2.f);

		if (GetTickCount() - dwTickStart > 1500)
			it_anim->second.logotype_delta[0] = ImLerp(it_anim->second.logotype_delta[0], 35.f, ImGui::GetIO().DeltaTime * 2.f);

		if (GetTickCount() - dwTickStart > 1900)
			it_anim->second.description_delta = ImLerp(it_anim->second.description_delta, 35.f, ImGui::GetIO().DeltaTime * 2.f);

		if (GetTickCount() - dwTickStart > 2200)
			it_anim->second.logotype_delta[1] = ImLerp(it_anim->second.logotype_delta[1], 35.f, ImGui::GetIO().DeltaTime * 2.5f);
	}

	ImRect image_bb(ImGui::GetWindowPos() + DynImVec2(435, 50), ImGui::GetWindowPos() + DynImVec2(435, 50) + DynImVec2(356, 175));

	ImGui::GetWindowDrawList()->AddRectFilled(info_rect.Min, info_rect.Max, ImGui::GetColorU32(ImGuiCol_TitleBg), ImGui::GetStyle().WindowRounding);

	if (media_pic) {
		ImGui::GetWindowDrawList()->AddImageRounded(media_pic, info_rect.Min, info_rect.Max, ImVec2(0, 0), ImVec2(1, 1), ImColor(1.f, 1.f, 1.f, ImGui::GetStyle().Alpha), ImGui::GetStyle().WindowRounding);
	}
	ImGui::GetWindowDrawList()->AddRectFilled(info_rect.Max - ImVec2(info_rect.GetSize().x, info_rect.GetSize().y / 2.48f), info_rect.Max, ImGui::GetColorU32(ImGuiCol_TitleBg), ImGui::GetStyle().WindowRounding, ImDrawFlags_RoundCornersBottom);
	ImGui::GetWindowDrawList()->AddRectFilled(info_rect.Min, info_rect.Max, ImColor(0.109f, 0.109f, 0.121f, 0.75f * ImGui::GetStyle().Alpha),
		ImGui::GetStyle().WindowRounding);

	ImGui::GetWindowDrawList()->AddRectFilledMultiColor(info_rect.Min,
		info_rect.Max - ImVec2(0, info_rect.GetSize().y / 2.49f),
		GetColorWithAlpha(ImGui::GetColorU32(ImGuiCol_TitleBg), 0.f),
		GetColorWithAlpha(ImGui::GetColorU32(ImGuiCol_TitleBg), 0.f),
		ImGui::GetColorU32(ImGuiCol_TitleBg),
		ImGui::GetColorU32(ImGuiCol_TitleBg));

	ImVec2 back_btn_pos = info_rect.Min + DynImVec2(20, 18);
	ImVec2 back_btn_size = DynImVec2(34, 34);
	ImRect back_bb(back_btn_pos, back_btn_pos + back_btn_size);
	ImVec2 back_center = back_bb.GetCenter();

	bool is_hovered = back_bb.Contains(ImGui::GetMousePos());
	static float back_hover_anim = 0.f;
	back_hover_anim = ImLerp(back_hover_anim, is_hovered ? 1.f : 0.f, ImGui::GetIO().DeltaTime * 12.f);

	if (is_hovered) {
		ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		ImGui::SetTooltip("Back to products");
	}

	// Soft glow on hover
	if (back_hover_anim > 0.05f) {
		ImGui::GetForegroundDrawList()->AddShadowCircle(back_center, 17.f, ImColor(255, 140, 40, int(130 * back_hover_anim * ImGui::GetStyle().Alpha)), 26.f, ImVec2(0, 0), 36);
	}

	ImU32 circle_bg = ImColor(
		20 + int(15 * back_hover_anim),
		22 + int(20 * back_hover_anim),
		30 + int(35 * back_hover_anim),
		int((210 + 35 * back_hover_anim) * ImGui::GetStyle().Alpha)
	);
	ImU32 circle_border = ImColor(
		int(160 + 95 * back_hover_anim),
		int(160 + 95 * back_hover_anim),
		int(180 + 75 * back_hover_anim),
		int((50 + 170 * back_hover_anim) * ImGui::GetStyle().Alpha)
	);

	ImGui::GetForegroundDrawList()->AddCircleFilled(back_center, 17.f, circle_bg, 36);
	ImGui::GetForegroundDrawList()->AddCircle(back_center, 17.f, circle_border, 36, 1.5f);

	ImGui::PushFont(ImguiDynamicSize::medium_fonts[4]);
	ImVec2 icon_size = ImGui::CalcTextSize(ICON_LEFT_LINE);
	ImVec2 icon_pos = back_center - icon_size * 0.5f;
	ImU32 icon_color = ImColor(1.f, 1.f, 1.f, (0.75f + 0.25f * back_hover_anim) * ImGui::GetStyle().Alpha);
	ImGui::GetForegroundDrawList()->AddText(icon_pos, icon_color, ICON_LEFT_LINE);
	ImGui::PopFont();

	if (is_hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
		ResetInjectionState();
		plugin_systems::imgui_menu::get_instance().lock()->set_current_tab(g_tabs->at(TAB_ID_PRODUCT));
	}

	ImGui::BeginChild("Media block", DynImVec2(390, 525), 0, ImGuiWindowFlags_NoScrollbar);
	{
		static bool is_fullscreen = false;
		ImGui::SetCursorPos(ImVec2(DynImVec2(17, 0).x, ImGui::GetCursorPos().y + DynImVec2(25, 0).x));
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(15, 15));
		ImGui::BeginGroup();
		{
			if (ImGui::MainImage("val_main", inject_pics[mini_selected], 100.f))
				is_fullscreen = true;

			const char* description = "SunSet - free & open source.\n"
				"Counter-Strike 2 external cheat.\n"
				"Runs fully local - no account needed.\n";

			ImGui::DescriptionBlock(ICON_APPROVED, info.product_name ? info.product_name : "Product", info.work_state ? info.work_state : "Local", description);

			if (inject_pics_count > 1) {
				ImGui::BeginChild("Mini images", ImVec2(0, 0));
				{
					for (int i = 0; i < inject_pics_count; ++i) {
						char thumb_id[32];
						sprintf_s(thumb_id, "val_main%d", i + 1);
						ImGui::MiniImage(thumb_id, inject_pics[i], &mini_selected, i);
						if (i + 1 < inject_pics_count)
							ImGui::SameLine();
					}
					ImGui::Dummy(ImVec2(1, 1));

					ImVec2 mouse_delta = ImGui::GetIO().MouseDelta;
					ScrollWhenDraggingOnVoid(ImVec2(-mouse_delta.x, 0.0f));
				} ImGui::EndChild();
			}
		}
		ImGui::EndGroup();
		ImGui::PopStyleVar();

		static float zoom_alpha = 0.f;

		ImRect zoom_bb(ImVec2(100, 95), ImGui::GetMainViewport()->Size - ImVec2(100, 95));

		const auto linear_hash = ani_gui::calculate_animation_hash("hint_image"_sh, ImGui::GetID("hint_image"), ImGui::GetCurrentWindow());
		if (!ani_gui::is_animation_exists(linear_hash)) {
			add_animation(
				linear_hash,
				std::make_unique<ani_gui::animations::cubic_bezier>(std::make_unique<ani_gui::animations::linear>(0.3f, false), ImVec4{ 0.68, -0.6, 0.32, 1.6 }));
		}

		auto& linear_anim = ani_gui::get_animation<ani_gui::animations::cubic_bezier>(linear_hash);

		static DWORD dwTickStartZoom = GetTickCount();
		static bool is_disable_wheel = false;

		if (!is_disable_wheel && ImGui::GetIO().MouseWheel != 0) {
			is_disable_wheel = true;
		}

		if (is_fullscreen) {
			if (!is_disable_wheel) {
				if (GetTickCount() - dwTickStartZoom > 2990) {
					linear_anim.set_inverted(true);
					if (GetTickCount() - dwTickStartZoom > 5300) {
						linear_anim.set_inverted(false);
						dwTickStartZoom = GetTickCount();
					}
				}
				else if (is_fullscreen) {
					linear_anim.set_inverted(false);
				}
			}
			else
				linear_anim.set_inverted(true);
		}

		zoom_alpha = ImLerp(zoom_alpha, is_fullscreen ? 1.f : 0.f, ImGui::GetIO().DeltaTime * 10.f);

		ImGui::PushStyleVar(ImGuiStyleVar_Alpha, zoom_alpha);

		ImGui::GetForegroundDrawList()->AddRectFilled(ImVec2(0, 0), ImGui::GetMainViewport()->Size, ImColor(24, 24, 24, int(190 * zoom_alpha)));

		if (zoom_alpha > 0.1f)
			ZoomImageExample(inject_pics[mini_selected]);

		ImRect zoomimage_bb(ImVec2(100, 95), ImGui::GetMainViewport()->Size - ImVec2(100, 95));

		if (is_fullscreen) {
			ImGui::GetForegroundDrawList()->AddRectFilled(zoomimage_bb.Min, zoomimage_bb.Max, ImColor(24, 24, 24, int(150 * linear_anim.get_progress())), ImGui::GetStyle().FrameRounding);
			ImGui::GetForegroundDrawList()->AddRect(zoomimage_bb.Min, zoomimage_bb.Max, ImColor(1.f, 1.f, 1.f, 0.05f), ImGui::GetStyle().FrameRounding, 0, 3.f);

			ImRotateStart();
			ImGui::PushFont(ImguiDynamicSize::regular_fonts[8]);
			ImGui::GetForegroundDrawList()->AddText(zoomimage_bb.GetCenter() - ImGui::CalcTextSize(ICON_DISK) / 2 - ImVec2(0, 35), ImColor(255, 255, 255, int(230 * linear_anim.get_progress())), ICON_DISK);
			ImGui::PopFont();
			ImRotateEnd((3.14f * linear_anim.get_progress()) * 2);

			ImGui::PushFont(ImguiDynamicSize::regular_fonts[5]);
			ImGui::GetForegroundDrawList()->AddText(zoomimage_bb.GetCenter() - ImGui::CalcTextSize("Use mouse wheel for zoom") / 2, ImColor(255, 255, 255, int(230 * linear_anim.get_progress())), "Use mouse wheel for zoom");
			ImGui::PopFont();
		}
		ImGui::PopStyleVar();

		const char* prod_name = info.product_name ? info.product_name : "Product";
		ImGui::GetWindowDrawList()->AddText(image_bb.Min + ImVec2(20, 20), ImColor(1.f, 1.f, 1.f, 1.f), prod_name);

		ImVec2 dot_c = image_bb.Min + ImVec2(32 + ImGui::CalcTextSize(prod_name).x, 20 + ImGui::CalcTextSize(prod_name).y / 2);
		ImU32 shadow_c, fill_c, border_c, text_c;
		if (info.status == 0) {
			shadow_c = ImColor(135, 255, 169, int((155 * ImGui::GetStyle().Alpha)));
			fill_c = ImColor(135, 255, 169, int((105 * ImGui::GetStyle().Alpha)));
			border_c = ImColor(135, 255, 169, int((255 * ImGui::GetStyle().Alpha)));
			text_c = ImColor(135, 255, 169, int((235 * ImGui::GetStyle().Alpha)));
		} else if (info.status == 1) {
			shadow_c = ImColor(255, 185, 60, int((155 * ImGui::GetStyle().Alpha)));
			fill_c = ImColor(255, 185, 60, int((115 * ImGui::GetStyle().Alpha)));
			border_c = ImColor(255, 185, 60, int((255 * ImGui::GetStyle().Alpha)));
			text_c = ImColor(255, 185, 60, int((235 * ImGui::GetStyle().Alpha)));
		} else {
			shadow_c = ImColor(255, 135, 135, int((125 * ImGui::GetStyle().Alpha)));
			fill_c = ImColor(255, 135, 135, int((125 * ImGui::GetStyle().Alpha)));
			border_c = ImColor(255, 135, 135, int((255 * ImGui::GetStyle().Alpha)));
			text_c = ImColor(255, 135, 135, int((235 * ImGui::GetStyle().Alpha)));
		}

		ImGui::GetWindowDrawList()->AddShadowCircle(dot_c, 5.f, shadow_c, 35.f, ImVec2(0, 0), 36);
		ImGui::GetWindowDrawList()->AddCircleFilled(dot_c, 5.f, fill_c, 36);
		ImGui::GetWindowDrawList()->AddCircle(dot_c, 5.f, border_c, 36, 2.f);

		const char* disp_state = info.work_state ? info.work_state : "Local";
		ImGui::PushFont(ImguiDynamicSize::medium_fonts[3]);
		ImVec2 disp_pos = ImVec2(dot_c.x + 12.0f, image_bb.Min.y + 20.0f + (ImGui::CalcTextSize(prod_name).y - ImguiDynamicSize::medium_fonts[3]->FontSize) * 0.5f);
		ImGui::GetWindowDrawList()->AddText(disp_pos, text_c, disp_state);
		ImGui::PopFont();

		if (is_fullscreen && ImGui::IsKeyPressed(ImGuiKey_Escape))
			is_fullscreen = false;

	} ImGui::EndChild();

	ImGui::GetWindowDrawList()->AddShadowCircle(ImGui::GetCurrentWindow()->Rect().GetBR() - DynImVec2(200, 100), 60.f, GetColorWithAlpha(ImGui::GetColorU32(ImGuiCol_ButtonActive), 0.5f - (1.f - ImGui::GetStyle().Alpha)), 700.f, ImVec2(0, 0), 0, 360);

	ImGui::SetCursorPos(ImVec2(435, 14)); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8, 5));
	ImGui::BeginChild("Product block1", DynImVec2(355, ImGui::GetContentRegionAvail().y), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
	{
		static const float fallback_values[] = { 100.0f, 150.0f, 180.0f, 230.0f, 330.0f, 210.0f, 300.0f, 320.0f, 325.0f };
		static const char* fallback_months[] = {
			"Jan", "Feb", "Mar", "Apr", "May",
			"Jun", "Jul", "Aug", "Sep", "Oct",
			"Nov", "Dec"
		};

		const float* values_ptr = fallback_values;
		int values_count = IM_ARRAYSIZE(fallback_values);
		int values_offset = 0;
		std::vector<const char*> lower_block;
		for (size_t i = 0; i < IM_ARRAYSIZE(fallback_months); i++) {
			lower_block.push_back(fallback_months[i]);
		}

		ImGui::DiagramLine(ImGuiPlotType_Lines, "Telemetry", MyValueGetter, (void*)values_ptr, values_count, values_offset, lower_block,
			nullptr, 0.0f, 500.0f, ImVec2(320, 92));

		ImGui::InformationBlock(ICON_CERTIFICATE, "Version", "v2.0");
		ImGui::InformationBlock(ICON_WORLD, "Status", "Local");
		ImGui::InformationBlock(ICON_APPROVED, "Access", "Free & Open Source");

		ImGui::Spacing();
		ImGui::PushFont(ImguiDynamicSize::bold_fonts[3]);
		ImGui::Text("Community:");
		ImGui::PopFont();

		ImGui::Spacing();

		ImGui::PushFont(ImguiDynamicSize::regular_fonts[2]);
		if (ImGui::Selectable("Discord - discord.gg/cFv8GGywkw")) {
			ShellExecuteA(nullptr, "open", "https://discord.gg/cFv8GGywkw", nullptr, nullptr, SW_SHOWNORMAL);
		}
		if (ImGui::Selectable("YouTube - @TagliaficoHvH123")) {
			ShellExecuteA(nullptr, "open", "https://www.youtube.com/@TagliaficoHvH123", nullptr, nullptr, SW_SHOWNORMAL);
		}
		ImGui::PopFont();

		ImGui::Spacing();
		ImGui::Dummy(DynImVec2(0, 8));

		if (ImGui::LoadingButton("Launch CS2 External", DynImVec2(350, 48), g_inject_status_external, 0, false)) {
			if (g_inject_status_external != INJECTION) {
				LaunchCS2External(g_inject_status_external);
			}
		}

		INJECT_STATUSES active_status = NONE;
		if (g_inject_status_internal != NONE) active_status = g_inject_status_internal;
		else if (g_inject_status_external != NONE) active_status = g_inject_status_external;
		else if (g_inject_status != NONE) active_status = g_inject_status;

		ImGui::Dummy(DynImVec2(0, 8));
		ImGui::RenderLaunchProgressBar(350.0f, active_status);

		static DWORD dwTickStartReset = GetTickCount();
		if (g_inject_status == SUCCES || g_inject_status == FAILED ||
		    g_inject_status_internal == SUCCES || g_inject_status_internal == FAILED ||
		    g_inject_status_external == SUCCES || g_inject_status_external == FAILED) {
			if (GetTickCount() - dwTickStartReset > 2500) {
				ResetInjectionState();
				dwTickStartReset = GetTickCount();
			}
		} else {
			dwTickStartReset = GetTickCount();
		}

	} ImGui::EndChild(); ImGui::PopStyleVar();

	notifications::NotifyUpdate(ImGui::GetWindowPos(), false);
}
}
