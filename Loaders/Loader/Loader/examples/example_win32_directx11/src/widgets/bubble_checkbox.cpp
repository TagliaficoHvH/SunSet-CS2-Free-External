//
// Created by n08i40k on 10.04.2024.
//

#include "bubble_checkbox.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <animation_manager2.h>
#include <animation_manager2.h>
#include "render/check_mark_rotated.h"
#include "text_with_description.h"

#include "hash_string.h"
#include "imgui/animation/animation_pack.h"
#include "imgui/animation/impl/linear_with_target.h"

bool
ImGui::BubbleCheckbox(
	const char* label,
	bool*       v) {
	auto* window = GetCurrentWindow();
	if (window->SkipItems)
		return false;

	auto&       g          = *GImGui;
	const auto& style      = g.Style;
	const auto  id         = window->GetID(label);
	const auto  label_size = CalcTextSize(label, nullptr, true);

	const float  square_sz = GetFrameHeight();
	const auto   pos       = window->DC.CursorPos;
	const ImRect total_bb(pos,
	                      pos + ImVec2(square_sz + (label_size.x > 0.0F
	                                                ? style.ItemInnerSpacing.x + label_size.x
	                                                : 0.0F),
	                                   label_size.y + style.FramePadding.y * 2.0F));
	ItemSize(total_bb, style.FramePadding.y);
	if (!ItemAdd(total_bb, id))
		return false;

	bool hovered;
	bool held;
	bool pressed = ButtonBehavior(total_bb, id, &hovered, &held);
	if (pressed) {
		*v = !*v;
		MarkItemEdited(id);
	}

	const uint32_t linear_hash = ani_gui::calculate_animation_hash("checkbox_linear"_sh, id);
	if (!ani_gui::is_animation_exists(linear_hash)) { add_animation( linear_hash, std::make_unique<ani_gui::animations::linear_with_target>(1.F, 3.F)); }
	auto& linear_anim = ani_gui::get_animation<ani_gui::animations::linear_with_target>(linear_hash);

	if (*v)
		linear_anim.set_target(1.F);
	else if (hovered)
		linear_anim.set_target(0.5F);
	else
		linear_anim.set_target(0.F);

	auto linear_current = linear_anim.get_progress();

	const ImRect check_bb(pos + ImVec2{0.F, label_size.y / 4},
	                      pos + ImVec2(square_sz, square_sz) + ImVec2{0.F, label_size.y / 4});

	RenderNavHighlight(total_bb, id);
	RenderFrame(check_bb.Min,
	            check_bb.Max,
	            -1,
	            true,
	            style.FrameRounding);

	if (const float mark_size_mult = linear_current * 0.8F;
		mark_size_mult > 0) {
		const float new_sq_size = mark_size_mult * square_sz;
		const float pad         = (square_sz - new_sq_size) / 2;
		const float degree      = linear_current * (360.F * 2);

		RenderCheckMarkRotated(window->DrawList,
		                       check_bb.Min + ImVec2(pad, pad),
		                       GetColorU32(ImGuiCol_CheckMark),
		                       new_sq_size,
		                       degree);
	}

	auto label_pos = ImVec2(check_bb.Max.x + style.ItemInnerSpacing.x, total_bb.Min.y + style.FramePadding.y);
	if (label_size.x > 0.0F) {
		const auto cursor_pos = GetCursorScreenPos();
		SetCursorScreenPos(label_pos);
		TextWithDescription(label);
		SetCursorScreenPos(cursor_pos);
	}



	return pressed;
}


