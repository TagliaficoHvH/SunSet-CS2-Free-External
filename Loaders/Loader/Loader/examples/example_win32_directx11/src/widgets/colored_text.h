#pragma once

#include <cstdarg>
#include "dynamic_size/dyn_im_vec2.h"
#include "dynamic_size/imgui_dynamic_size.h"

enum ImColoredTextFlags {
	ImColoredTextFlags_Align_Left = 0,
	ImColoredTextFlags_Align_Center = 1 << 0,
	ImColoredTextFlags_Align_Right = 1 << 1
};

namespace ImGui {
	void ColoredTextEx(ImColoredTextFlags flags, const char* fmt, ...);
	void ColoredText(const char* fmt, ...);
	void GradientText(const char* fmt, ...);

	void InformationBlock(const char* icon, const char* label, const char* hint);
	void DescriptionBlock(const char* icon, const char* label, const char* hint, const char* description);
    void ColoredTextV(ImColoredTextFlags flags, const char* fmt, va_list args);
}