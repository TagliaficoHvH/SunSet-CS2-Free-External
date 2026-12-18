//
// Created by SystemX on 11.08.2024.
//

#ifndef HEXAGON_H
#define HEXAGON_H
#include <imgui.h>
#include <iostream>
#include <vector>
#include <string>
#include <imgui_internal.h>
#include "fonts/icomoon_icons.h"
#include "dynamic_size/imgui_dynamic_size.h"


#include <animation_manager.h>
#include <animation_manager2.h>
#include "imgui/animation/impl/color.h"
#include "imgui/animation/impl/linear.h"
#include "imgui/animation/impl/linear_with_target.h"
#include "imgui/animation/impl/cubic_bezier.h"
#include "imgui/animation/impl/linear_with_target_2_d.h"

#include "math/vector2.h"

#include "hash_string.h"
#include "dynamic_size/dyn_im_vec2.h"

inline void Loading_Circle(ImVec2 pos, float thickness, float radius, float alpha) {
	// Setup
	auto front = ImGui::GetForegroundDrawList(); // also you can use GetWindowDrawList() or GetBackgroundDrawList()
	static float arc_size = 0.45f; // 0.f < x < 2.f

	const auto linear_hash = ani_gui::calculate_animation_hash("loading_circle"_sh, ImGui::GetID("circle_loading"));
	if (!ani_gui::is_animation_exists(linear_hash)) { add_animation( linear_hash, std::make_unique<ani_gui::animations::cubic_bezier>(std::make_unique<ani_gui::animations::linear>(0.6f, false), ImVec4{.65, 0, .35, 1}));}

	auto& linear_anim = ani_gui::get_animation<ani_gui::animations::cubic_bezier>(linear_hash);

	float current_linear = linear_anim.get_progress();

	if(linear_anim.is_finished())
		linear_anim.reset();

	static float position = 0.f;
	position = (IM_PI * 2.f) * (current_linear * 2);

	front->AddCircle(pos, radius, GetColorWithAlpha(ImGui::GetColorU32(ImGuiCol_ButtonActive), alpha / 3), 360, thickness);

	float initialAngle = IM_PI * (1.5f + arc_size) + position;
	ImVec2 initialPos = ImVec2(pos.x + ImCos(initialAngle) * radius, pos.y + ImSin(initialAngle) * radius);

	float spaceBetweenCircles = 3.f;
	float circleRadius = 4.f;
	ImVec2 currentPos = initialPos;

	for (int i = 0; i < 40; i++)
	{
		front->AddCircleFilled(currentPos, circleRadius, GetColorWithAlpha(ImGui::GetColorU32(ImGuiCol_ButtonActive), (i / 40.f) - (1.f - alpha) ));
		front->AddShadowCircle(currentPos, circleRadius, GetColorWithAlpha(ImGui::GetColorU32(ImGuiCol_ButtonActive), (i / 40.f) - (1.f - alpha)), thickness, ImVec2(0,0));

		float nextAngle = initialAngle + i * (spaceBetweenCircles / radius); //         
		currentPos = ImVec2(pos.x + ImCos(nextAngle) * radius, pos.y + ImSin(nextAngle) * radius); //     
	}
}

class hexagon {
private:
	ImVec2 next_position;
	ImVec2 points[6];

	ImVec2 cos_sin[6] = { ImVec2(-4.37114e-08, 1), ImVec2(-0.866025, 0.5), ImVec2(-0.866025, -0.5), ImVec2(1.19249e-08, -1), ImVec2(0.866026, -0.5), ImVec2(0.866025, 0.5) };

public:


	void draw(float  radius, ImVec2 center, std::string icon, std::string description, float anim_delta) {
		for (int i = 0; i < 6; i++) {
			points[i] = ImVec2(center.x + radius * cos_sin[i].x, center.y + radius * cos_sin[i].y);
		}

		std::string hexagon_name = "Honey" + icon + description;


		vector2f mouse_pos(ImGui::GetMousePos());

		bool hovered = mouse_pos.contains_polygon(points, 6);

		ImGui::PushFont(ImguiDynamicSize::medium_fonts[9]);

		ImGui::GetForegroundDrawList()->AddConvexPolyFilled(points, 6, ImGui::GetColorU32(ImGuiCol_WindowBg));

		if(icon == "loading") {

			const auto linear_hash = ani_gui::calculate_animation_hash("loading_linear"_sh, ImGui::GetID("loading"));
			if (!ani_gui::is_animation_exists(linear_hash)) { add_animation( linear_hash, std::make_unique<ani_gui::animations::cubic_bezier>(std::make_unique<ani_gui::animations::linear>(0.6f, false), ImVec4{.65, 0, .35, 1}));}

			auto& linear_anim = ani_gui::get_animation<ani_gui::animations::cubic_bezier>(linear_hash);

			float current_linear = linear_anim.get_progress() - (1.f - anim_delta);

			if(linear_anim.is_finished())
				linear_anim.set_inverted(!linear_anim.is_inverted());

			float default_value = 15.f;
			float static_icon_offset = radius / 3;

			float radius_offset = linear_anim.is_inverted() ? default_value : (default_value * current_linear);
			float thinkess_offset = linear_anim.is_inverted() ? (default_value * current_linear) : default_value;

			//ImGui::GetForegroundDrawList()->AddCircle(center, radius / 2 + radius_offset, GetColorWithAlpha(ImGui::GetColorU32(ImGuiCol_ButtonActive), current_linear), 360, thinkess_offset);

			Loading_Circle(center, thinkess_offset, radius / 5 + radius_offset, current_linear);



		}

		ImGui::PopFont();
	}
};

inline bool honey_is_active = false;
static bool honey_is_full;

static class honey {
private:

	float spacing = 108 * 4.055f;
	ImVec2 center;
	float  radius = 63.35f * 4;
	ImVec2 positions[7];
	ImVec2 cos_sin[6] = { ImVec2(1, 0), ImVec2(0.5, 0.866025), ImVec2(-0.5, 0.866025), ImVec2(-1, -8.74228e-08), ImVec2(-0.5, -0.866025), ImVec2(0.5, -0.866025) };
	bool active[10];

public:
	hexagon hexagon;

	void update(int id) {
		active[0] = true;
	}

	void draw(bool active, std::vector<std::string> icons, std::vector<std::string> descriptions) {

		center = ImGui::GetMainViewport()->GetCenter();

		const auto linear_hash = ani_gui::calculate_animation_hash("honey_linear"_sh, ImGui::GetID("Honey"));
		if (!ani_gui::is_animation_exists(linear_hash)) {
			add_animation(
				linear_hash,
				std::make_unique<ani_gui::animations::cubic_bezier>(std::make_unique<ani_gui::animations::linear>(1.f, false), ImVec4{.65, 0, .35, 1}));
		}

		auto& linear_anim = ani_gui::get_animation<ani_gui::animations::cubic_bezier>(linear_hash);

		linear_anim.set_inverted(active ? false : true);
		float current_linear = linear_anim.get_progress();

		honey_is_active = active || (current_linear > 0.001f);
		honey_is_full = current_linear > 0.9f;

		hexagon.draw(radius * current_linear, center, "loading", "15", current_linear);

		for (int i = 0; i < icons.size(); i++) {
			positions[i] = center - ImVec2(spacing * cos_sin[i].x, spacing * cos_sin[i].y);

			hexagon.draw(radius * current_linear, positions[i], icons[i], descriptions[i], current_linear);
		}
	}
};

#endif //HEXAGON_H
