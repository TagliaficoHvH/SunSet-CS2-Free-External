#include "centered_text.h"
#include "colored_text.h"

#include "imgui_internal.h"

namespace ImGui {
void
CenteredText(const char* fmt,
	...) {
	if (const auto* const window = GetCurrentWindow();
		window->SkipItems)
		return;

	const char* text;
	const char* text_end; {
		va_list args;
		va_start(args, fmt);
		ImFormatStringToTempBufferV(&text, &text_end, fmt, args);
		va_end(args);
	}

	ImVec2 text_cursor_pos = {
		((GetWindowSize().x - CalcTextSize(text, text_end).x) / 2),
		GetCursorPos().y
	};

	NewLine();
	auto next_cursor_pos = GetCursorPos();

	SetCursorPos(text_cursor_pos);
	ColoredText(text, text_end, ImGuiTextFlags_NoWidthForLargeClippedText);

	SetCursorPos(next_cursor_pos);
}
}
