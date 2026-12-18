//
// Created by n08i40k on 26.07.2024.
//

#ifndef SEMI_DRAW_H
#define SEMI_DRAW_H
#include "../../imgui/imgui.h"


namespace ImGui {
void
SemiDraw(
	ImDrawList* draw_list,
	ImVec2      min,
	ImVec2      max,
	ImU32       foreground_col,
	ImU32       background_col,
	float       rounding);
}

#endif //SEMI_DRAW_H
