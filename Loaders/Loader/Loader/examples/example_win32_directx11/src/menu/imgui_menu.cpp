//
// Created by n08i40k on 18.01.2024.
//

#include "imgui_menu.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <ranges>

#include "hash_string.h"

#include <iostream>
#include <windows.h>

#include "dynamic_size/dyn_im_vec2.h"
#include "dynamic_size/dyn_im_vec2.h"
#include "render/semi_draw.h"
#include <animation_manager.h>
#include <animation_manager2.h>
#include "imgui/animation/impl/color.h"

#include "imgui/animation/impl/linear.h"
#include "imgui/animation/impl/linear_with_target.h"
#include "menu/tab_table.h"
#include "render/hexagon.h"
#include "render/image_bytes.h"
#include "render/ImageLoader.h"
#include "tabs/tabs.h"


namespace plugin_systems {
imgui_menu::imgui_menu(
	const imgui_menu_flags flags): flags(flags) {}

void
imgui_menu::render_tab_list_button(
	const size_t  tab_idx,
	const ImVec2& tab_size,
	const float   invisible_border_size) {
	const auto& [tab_name, tab_description, render_callback] = tabs.at(tab_idx);

	const auto& style  = ImGui::GetStyle();
	auto*       window = ImGui::GetCurrentWindow();

	const auto start_point = ImGui::GetCursorScreenPos();
	ImRect     bb{start_point, ImVec2{start_point.x + tab_size.x, start_point.y + tab_size.y}};

	const ImGuiID id = window->GetID(tab_name.c_str());
	if (!ImGui::ItemAdd(bb, id))
		return;

	bool hovered;
	bool held;

	if (ImGui::ButtonBehavior(bb, id, &hovered, &held))
		pending_tab_idx = tab_idx;

	auto text_color = style.Colors[ImGuiCol_Text];

	if (tab_idx != next_tab_idx) {
		if (held) {
			text_color.x *= 0.9F;
			text_color.y *= 0.9F;
			text_color.z *= 0.9F;
		}
		else if (hovered) {
			text_color.x *= 0.75F;
			text_color.y *= 0.75F;
			text_color.z *= 0.75F;
		}
		else
			text_color = style.Colors[ImGuiCol_TextDisabled];
	}

	enum color_idx: size_t {
		COLOR_IDX_DEFAULT = 0,
		COLOR_IDX_HOVERED,
		COLOR_IDX_ACTIVE
	};
	constexpr static std::array color_targets{
		0.F,
		0.5F,
		1.F
	};

	ImGui::PushStyleColor(ImGuiCol_Text, text_color);
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + invisible_border_size);
	ImGui::Indent(invisible_border_size);

	ImGui::Text("%s", tab_name.c_str());
	ImGui::PushFont(ImGui::GetIO().Fonts->Fonts[DYNAMIC_FONT_DESCRIPTION]);
	ImGui::Text("%s", tab_description.c_str());
	ImGui::PopFont();

	ImGui::Unindent(invisible_border_size);
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + invisible_border_size);
	ImGui::PopStyleColor();
}

void
imgui_menu::render_tab_list() {
	ImGui::BeginChild("tab_selector", DynImVec2(150.F, -1.F));

	const auto& io    = ImGui::GetIO();
	const auto& style = ImGui::GetStyle();

	const float invisible_border_size = 10 * ImguiDynamicSize::get_current_scale_factor();
	const float text_height = io.Fonts->Fonts[DYNAMIC_FONT_MAIN]->FontSize + io.Fonts->Fonts[DYNAMIC_FONT_DESCRIPTION]->
			FontSize + style.ItemSpacing.y;
	const ImVec2 tab_size{
		ImGui::GetContentRegionAvail().x,
		(invisible_border_size * 2) + (style.ChildBorderSize * 2) + text_height
	};

	for (const auto& tab_index : tabs | std::views::keys)
		render_tab_list_button(tab_index, tab_size, invisible_border_size);

	ImGui::EndChild();

	ImGui::SameLine();
}


void
imgui_menu::render() {
	if (!show)
		return;

	if (tabs.empty())
		return;


	ImGui::SetNextWindowPos(ImVec2{0, 0});
	ImGui::SetNextWindowSize(DynImVec2{860, 560});

	ImGui::Begin("##PROJECT_NAME-menu", nullptr, ImGuiWindowFlags_NoDecoration);
	auto* window = ImGui::GetCurrentWindow();

	window->DrawList->AddRectFilled(ImGui::GetWindowPos(), ImGui::GetWindowPos() + ImGui::GetWindowSize(), ImGui::GetColorU32(ImGuiCol_WindowBg), ImGui::GetStyle().WindowRounding);
	//window->DrawList->AddImage(bg_img.image(), ImGui::GetWindowPos(), ImGui::GetWindowPos() + ImGui::GetWindowSize(), ImVec2(0,0), ImVec2(1,1), ImColor(1.f, 1.f, 1.f, 0.1f));


	// CHILD COLOR
	const auto window_color = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
	// ImGui::PushStyleColor(ImGuiCol_ChildBg, window_color);

	// Module selector
	if ((flags & IMGUI_MENU_FLAGS_NO_LIST) == 0)
		render_tab_list();


	if(current_tab_idx == TAB_ID_AUTH)
		ImGui::GetForegroundDrawList()->AddShadowCircle(ImGui::GetWindowPos() + DynImVec2(835.f, -75.f), 75.f, ImColor(255, 140, 40, 255), 1000.f, ImVec2(0,0), 0, 360);
	else
		ImGui::GetForegroundDrawList()->AddShadowCircle(ImGui::GetWindowPos() + DynImVec2(0.f, -75.f), 75.f, ImColor(255, 140, 40, 255), 1000.f, ImVec2(0,0), 0, 360);
	ImGui::GetForegroundDrawList()->AddShadowCircle(ImVec2(ImGui::GetCurrentWindow()->Rect().GetCenter().x, ImGui::GetCurrentWindow()->Rect().GetCenter().y + ImGui::GetCurrentWindow()->Rect().GetSize().y / 2), 5.f, GetColorWithAlpha(ImGui::GetColorU32(ImGuiCol_ButtonActive), 0.25f - (1.f - ImGui::GetStyle().Alpha) / 4), 1400.f, ImVec2(0,0), 0, 360);

	ImGui::SetCursorPos(DynImVec2(18, 18));

	// Render tab data
	ImGui::BeginChild("tab_data");

	const auto swap_anim_hash = ani_gui::calculate_animation_hash("menu_swap"_sh, 0, window);
	if (!ani_gui::is_animation_exists(swap_anim_hash))
		add_animation(swap_anim_hash, ani_gui::animations::linear::unique(0.4F, false));
	auto& swap_anim = ani_gui::get_animation<ani_gui::animations::linear>(swap_anim_hash);

	const auto* tab_window = ImGui::GetCurrentWindow();
	const auto  bb         = tab_window->Rect();

	if (current_tab_idx == next_tab_idx && next_tab_idx != pending_tab_idx && swap_anim.is_finished()) {
		static DWORD dwTickStart = GetTickCount();
		if (GetTickCount() - dwTickStart > 3500) {
			swap_anim.reset();
			cursor_position = vector2f{ImGui::GetMousePos()};
			cursor_position = cursor_position.bound<ImVec2>(bb.Min, bb.Max);
			next_tab_idx    = pending_tab_idx;
			dwTickStart = GetTickCount();
		}
	}

	if (current_tab_idx != next_tab_idx && swap_anim.is_finished()) {
		static DWORD dwTickStart2 = GetTickCount();
		if (GetTickCount() - dwTickStart2 > 600) {
			current_tab_idx = next_tab_idx;
			dwTickStart2 = GetTickCount();
		}
	}

	constexpr int window_flags =
			ImGuiWindowFlags_NoDecoration |
			ImGuiWindowFlags_NoNav |
			ImGuiWindowFlags_NoInputs |
			ImGuiWindowFlags_NoBackground;

	if (const float animation_value = swap_anim.get_progress();
		current_tab_idx != next_tab_idx) {
		const auto cursor     = ImGui::GetCursorPos();
		const bool first_step = animation_value < 0.5F;

		if (first_step) {
			ImGui::BeginChild("tab_prev_view", {}, 0, window_flags);
			tabs[current_tab_idx].render_callback();
			ImGui::EndChild();
		}
		else {
			ImGui::BeginChild("tab_view", {}, 0, window_flags);
			tabs[next_tab_idx].render_callback();
			ImGui::EndChild();
		}

		ImGui::SetCursorPos(cursor);

		ImGui::BeginChild("circle", {}, 0, window_flags);
		ImGui::EndChild();
	}
	else {
		ImGui::BeginChild("tab_view", {}, 0, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoDecoration);
		tabs[current_tab_idx].render_callback();
		ImGui::EndChild();
	}

	honey honey_contol;

	std::vector<std::string> hex_icons(6, ICON_LEFT_LINE);
	std::vector<std::string> hex_description = {"Hello1", "Hello2", "Hello3", "Hello4", "Hello5", "Hello6"};

	honey_contol.draw(pending_tab_idx != current_tab_idx ? true : false, hex_icons, hex_description);

	ImGui::EndChild();

	// CHILD COLOR
	// ImGui::PopStyleColor();

	if (ImGui::CloseButton(ImGui::GetID("close"), window->Pos + DynImVec2(820, 24))) {
		extern HWND g_hWnd;
		if (g_hWnd && IsWindow(g_hWnd)) {
			ShowWindow(g_hWnd, SW_HIDE);
		}
		TerminateProcess(GetCurrentProcess(), 0);
	}


	ImGui::End();
}

size_t
imgui_menu::emplace(
	std::string&&                title,
	std::string&&                description,
	const std::function<void()>& render_callback) {
	tabs.emplace(next_map_id,
	             menu_tab{
		             .title = std::move(title),
		             .description = std::move(description),
		             .render_callback = render_callback
	             });

	return next_map_id++;
}

void imgui_menu::set_current_tab(const size_t tab_id) {
	assert(tabs.contains(tab_id));

	pending_tab_idx = tab_id;
}

bool
imgui_menu::toggle() { return show = !show; }

bool
imgui_menu::is_show() const { return show; }

std::weak_ptr<imgui_menu>
imgui_menu::create_instance(
	const imgui_menu_flags flags) {

	return p_instance = std::make_shared<imgui_menu>(flags);
}

void
imgui_menu::delete_instance() {
	assert(p_instance != nullptr);

	p_instance.reset();
}

std::shared_ptr<imgui_menu> imgui_menu::p_instance = nullptr;
}
