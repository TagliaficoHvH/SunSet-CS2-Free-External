#include "colored_text.h"

#include <array>

#include "ext_main.h"
#include "imgui_internal.h"

#include <regex>

#include "fonts/icomoon_icons.h"

namespace ImGui {
void
ColoredText(const char* fmt,
	...) {
	va_list args;
	va_start(args, fmt);
	ColoredTextV(ImColoredTextFlags_Align_Left, fmt, args);
	va_end(args);
}

void GradientText(const char* fmt, ...) {
	va_list args;
	va_start(args, fmt);

	ImVec2 cursor_pos = ImGui::GetCursorScreenPos();

	const int vtx_idx_1 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
	ImGui::Text(fmt);
	const int vtx_idx_2 = ImGui::GetWindowDrawList()->VtxBuffer.Size;
	ImGui::ShadeVertsLinearColorGradientKeepAlpha(ImGui::GetWindowDrawList(), vtx_idx_1, vtx_idx_2, cursor_pos, cursor_pos + CalcTextSize(fmt), ImGui::GetColorU32(ImGuiCol_ButtonActive), ImGui::GetColorU32(ImGuiCol_ButtonHovered));

	va_end(args);
}

void InformationBlock(const char* icon, const char* label, const char* hint) {

    ImGuiWindow* window = GetCurrentWindow();
    if (window->SkipItems)
        return;

    ImGuiContext& g = *GImGui;
    const ImGuiStyle& style = g.Style;
    const ImGuiID id = window->GetID(label);
    const ImVec2 label_size = CalcTextSize(label, NULL, true);

    ImVec2 pos = window->DC.CursorPos;

    ImVec2 size = DynImVec2(355, 42);

    const ImRect bb(pos, pos + size);
    ItemSize(size, style.FramePadding.y);
    if (!ItemAdd(bb, id))
        return;

    bool hovered, held;
    bool pressed = ButtonBehavior(bb, id, &hovered, &held, 0);

	ImRect icon_bb(bb.Min, bb.Min + ImVec2(bb.GetSize().y, bb.GetSize().y));

    RenderNavHighlight(bb, id);
	ImGui::GetWindowDrawList()->AddRectFilledMultiColor(bb.Min, bb.Max, GetColorU32(ImGuiCol_WindowBg), GetColorWithAlpha(GetColorU32(ImGuiCol_WindowBg), 0.9f), GetColorWithAlpha( GetColorU32(ImGuiCol_WindowBg), 0.9f),GetColorU32(ImGuiCol_WindowBg), style.FrameRounding, 0);

	ImGui::GetWindowDrawList()->AddShadowCircle(icon_bb.GetCenter(), 8.f, GetColorWithAlpha(GetColorU32(ImGuiCol_ButtonActive), 0.3f), 55.f, ImVec2(0, 0.f), style.FrameRounding );

	PushFont(ImguiDynamicSize::medium_fonts[7]);
    ImGui::GetWindowDrawList()->AddText(icon_bb.GetCenter() - CalcTextSize(icon) / 2 - ImVec2(0, -2.f), ImColor(1.f, 1.f, 1.f, 1.f), icon);
	PopFont();

	const int vtx_idx_1 = ImGui::GetWindowDrawList()->VtxBuffer.Size;

    ImGui::GetWindowDrawList()->AddText(ImVec2(bb.Min.x + 50, bb.GetCenter().y - CalcTextSize(label).y / 2), ImColor(1.f, 1.f, 1.f, 1.f), label);

    const int vtx_idx_2 = ImGui::GetWindowDrawList()->VtxBuffer.Size;

    ImGui::ShadeVertsLinearColorGradientKeepAlpha(GetWindowDrawList(), vtx_idx_1, vtx_idx_2, ImVec2(bb.Min.x + 50, bb.GetCenter().y - CalcTextSize(label).y / 2), ImVec2(bb.Min.x + 50, bb.GetCenter().y - CalcTextSize(label).y / 2) + CalcTextSize(label),
                                                  GetColorU32(ImGuiCol_ButtonActive),
                                                  GetColorU32(ImGuiCol_ButtonHovered));


	const int vtx_idx_3 = ImGui::GetWindowDrawList()->VtxBuffer.Size;

	ImGui::GetWindowDrawList()->AddText(ImVec2(bb.Max.x - 18 - CalcTextSize(hint).x, bb.GetCenter().y - CalcTextSize(hint).y / 2), ImColor(1.f, 1.f, 1.f, 1.f), hint);

	std::string hint_str = hint ? hint : "";
	std::string hint_lower = hint_str;
	std::transform(hint_lower.begin(), hint_lower.end(), hint_lower.begin(), ::tolower);
	bool is_undetected = hint_lower.find("undetected") != std::string::npos;
	bool is_updating = hint_lower.find("updat") != std::string::npos;

	ImU32 col_active = is_updating ? GetColorU32(ImVec4(1.0f, 0.72f, 0.15f, 1.0f)) :
	                   (is_undetected ? GetColorU32(ImGuiCol_ButtonActive) : GetColorU32(ImVec4(1.f, 0.6f, 0.6f, 1.f)));
	ImU32 col_hovered = is_updating ? GetColorU32(ImVec4(1.0f, 0.50f, 0.05f, 1.0f)) :
	                    (is_undetected ? GetColorU32(ImGuiCol_ButtonHovered) : GetColorU32(ImVec4(1.f, 0.45f, 0.45f, 1.f)));

	const int vtx_idx_4 = ImGui::GetWindowDrawList()->VtxBuffer.Size;

	ImGui::ShadeVertsLinearColorGradientKeepAlpha(GetWindowDrawList(), vtx_idx_3, vtx_idx_4, ImVec2(bb.Max.x - 18 - CalcTextSize(hint).x, bb.GetCenter().y - CalcTextSize(hint).y / 2), ImVec2(bb.Max.x - 18 - CalcTextSize(hint).x, bb.GetCenter().y - CalcTextSize(hint).y / 2) + CalcTextSize(hint),
												  col_active,
												  col_hovered);

    if (g.LogEnabled)
        LogSetNextTextDecoration("[", "]");
}

void DescriptionBlock(const char* icon, const char* label, const char* hint, const char* description) {

    ImGuiWindow* window = GetCurrentWindow();
    if (window->SkipItems)
        return;

    ImGuiContext& g = *GImGui;
    const ImGuiStyle& style = g.Style;
    const ImGuiID id = window->GetID(icon);
    const ImVec2 label_size = CalcTextSize(label, NULL, true);
    const ImVec2 description_size = CalcTextSize(description, NULL, true);

    ImVec2 pos = window->DC.CursorPos;

    ImVec2 size = DynImVec2(355, 60 + description_size.y);

    const ImRect bb(pos, pos + size);
    const ImRect title_bb(pos, pos + DynImVec2(355, 55));
    ItemSize(size, style.FramePadding.y);
    if (!ItemAdd(bb, id))
        return;


	ImRect back_bb(title_bb.Min, title_bb.Min + ImVec2(title_bb.GetSize().y, title_bb.GetSize().y) + CalcTextSize(ICON_LEFT_LINE));

	ImRect icon_bb(title_bb.Min, title_bb.Min + ImVec2(title_bb.GetSize().y, title_bb.GetSize().y));


    bool hovered, held;
    bool pressed = ButtonBehavior(back_bb, id, &hovered, &held, 0);

    RenderNavHighlight(bb, id);

    ImGui::GetWindowDrawList()->AddRectFilled(bb.Min, bb.Max, GetColorU32(ImGuiCol_WindowBg), style.FrameRounding, 0);

	ImGui::GetWindowDrawList()->AddShadowCircle(icon_bb.GetCenter(), 8.f, GetColorWithAlpha(GetColorU32(ImGuiCol_ButtonActive), 0.3f), 55.f, ImVec2(0, 0.f), style.FrameRounding );

	PushFont(ImguiDynamicSize::medium_fonts[7]);
    ImGui::GetWindowDrawList()->AddText(icon_bb.GetCenter() - CalcTextSize(icon) / 2 - ImVec2(0, -2.f), ImColor(1.f, 1.f, 1.f, 1.f), icon);
	PopFont();

	const int vtx_idx_1 = ImGui::GetWindowDrawList()->VtxBuffer.Size;

    ImGui::GetWindowDrawList()->AddText(ImVec2(bb.Min.x + 50, title_bb.GetCenter().y - CalcTextSize(label).y / 2), ImColor(1.f, 1.f, 1.f, 1.f), label);

    const int vtx_idx_2 = ImGui::GetWindowDrawList()->VtxBuffer.Size;

    ImGui::ShadeVertsLinearColorGradientKeepAlpha(GetWindowDrawList(), vtx_idx_1, vtx_idx_2, ImVec2(bb.Min.x + 50, bb.GetCenter().y - CalcTextSize(label).y / 2), ImVec2(bb.Min.x + 50, bb.GetCenter().y - CalcTextSize(label).y / 2) + CalcTextSize(label),
                                                  GetColorU32(ImGuiCol_ButtonActive),
                                                  GetColorU32(ImGuiCol_ButtonHovered));

	std::string hint_str = hint ? hint : "";
	std::string hint_lower = hint_str;
	std::transform(hint_lower.begin(), hint_lower.end(), hint_lower.begin(), ::tolower);
	bool is_undetected = hint_lower.find("undetected") != std::string::npos;
	bool is_updating = hint_lower.find("updat") != std::string::npos;

	ImU32 col_active = is_updating ? GetColorU32(ImVec4(1.0f, 0.72f, 0.15f, 1.0f)) :
	                   (is_undetected ? GetColorU32(ImGuiCol_ButtonActive) : GetColorU32(ImVec4(1.f, 0.6f, 0.6f, 1.f)));
	ImU32 col_hovered = is_updating ? GetColorU32(ImVec4(1.0f, 0.50f, 0.05f, 1.0f)) :
	                    (is_undetected ? GetColorU32(ImGuiCol_ButtonHovered) : GetColorU32(ImVec4(1.f, 0.45f, 0.45f, 1.f)));

	const int vtx_idx_3 = ImGui::GetWindowDrawList()->VtxBuffer.Size;

	ImGui::GetWindowDrawList()->AddText(ImVec2(bb.Max.x - 18 - CalcTextSize(hint).x, title_bb.GetCenter().y - CalcTextSize(hint).y / 2), ImColor(1.f, 1.f, 1.f, 1.f), hint);

	const int vtx_idx_4 = ImGui::GetWindowDrawList()->VtxBuffer.Size;

	ImGui::ShadeVertsLinearColorGradientKeepAlpha(GetWindowDrawList(), vtx_idx_3, vtx_idx_4, ImVec2(bb.Max.x - 18 - CalcTextSize(hint).x, title_bb.GetCenter().y - CalcTextSize(hint).y / 2), ImVec2(bb.Max.x - 18 - CalcTextSize(hint).x, title_bb.GetCenter().y - CalcTextSize(hint).y / 2) + CalcTextSize(hint),
													col_active,
													col_hovered);

	PushFont(ImguiDynamicSize::medium_fonts[3]);
	window->DrawList->AddText(ImVec2(bb.Min.x + 10, bb.Min.y + 50.f), GetColorU32(ImGuiCol_TextDescription), description);
	PopFont();

}

void
ColoredTextEx(const ImColoredTextFlags flags,
              const char* fmt,
              ...) {
	va_list args;
	va_start(args, fmt);
	ColoredTextV(flags, fmt, args);
	va_end(args);
}

void
ColoredTextV(ImColoredTextFlags flags,
             const char* fmt,
             va_list args) {
	if (GetCurrentWindow()->SkipItems)
		return;

	std::string input; {
		const char* text;
		const char* text_end;
		ImFormatStringToTempBufferV(&text, &text_end, fmt, args);

		input = std::string(text, text_end);
	}

	std::vector<std::string> text_parts;
	std::vector<std::string> text_prefixes;

	// Алгоритм по получению префиксов и частей текста
	{
		struct prefix_match {
			size_t begin;
			size_t end;

			std::string match;
		};

		std::vector<prefix_match> matches{};

		// Получение списка цветовых кодов и их позиций в строке
		{
			static std::regex pattern("#[0-9a-fA-F]{6}");

			std::sregex_iterator iterator(input.cbegin(), input.cend(), pattern);
			std::sregex_iterator end;

			while (iterator != end) {
				const auto& match = *iterator;

				matches.emplace_back(
					match.position(),
					match.position() + match.length(),
					match.str()
				);

				++iterator;
			}
		}

		// Получение частей текста и отфильтровка префиксов для них
		{
			// Если в начале текста нету префикса - установка дефолтного
			if (matches.empty()) {
				text_prefixes.emplace_back("#000000");
				text_parts.emplace_back(input.begin(), input.end());
			}
			else {
				if (matches[0].begin > 0)
					text_prefixes.emplace_back("#000000");

				size_t offset = 0;
				for (auto& [begin, end, match] : matches) {
					if (begin > offset) {
						// Если перед префиксом есть текст (обычный, не другого префикса)
						text_prefixes.push_back(match);
						text_parts.emplace_back(
							std::offset(input.data(), offset),
							begin - offset);
					}
					else {
						if (begin == 0) // Если префикс в начале строки, то он добавляется в список
							text_prefixes.push_back(match);
						else // Иначе прошлый префикс заменяется новым (для случаев где 2 префикса подряд)
							text_prefixes[text_prefixes.size() - 1] = match;
					}

					offset = end;
				}

				if (input.size() > offset) { // Если после последнего префикса ещё есть текст
					text_parts.emplace_back(
						std::offset(input.data(), offset),
						input.size() - offset);
				}
			}
		}
	}

	if (flags != ImColoredTextFlags_Align_Left) {
		std::string clear_string;

		std::ranges::for_each(text_parts,
		                      [&clear_string](const std::string& part) { clear_string.append(part); });

		float text_width = CalcTextSize(clear_string.c_str()).x;
		SetCursorPosX(
			(GetContentRegionMax().x - text_width) * (((flags & ImColoredTextFlags_Align_Center) != 0)
				                                          ? 1.F / 2
				                                          : 1.F));
	}

	std::array<float, 3> source_color{};

	for (size_t i{}; i < text_parts.size(); ++i) {
		const auto* prefixStart = text_prefixes[i].c_str();

		for (uint8_t j{}; j < 3; ++j) {
			std::array<char, 3> source_color_buffer{};
			memcpy(source_color_buffer.data(), std::offset(prefixStart, (j * 2) + 1), 2);

			constexpr int radix = 16;
			constexpr int pixel_color = 256;

			source_color[j] = static_cast<float>(strtol(source_color_buffer.data(), nullptr, radix)) / pixel_color;
		}

		ImVec4 color;

		if ((source_color[0] != 0 || source_color[1] != 0 || source_color[2] != 0) &&
			(source_color[0] != 1 || source_color[1] != 1 || source_color[2] != 1))
			color = {source_color[0], source_color[1], source_color[2], 1};
		else
			color = GetStyle().Colors[ImGuiCol_Text];

		PushStyleColor(ImGuiCol_Text, color);
		TextEx(text_parts[i].c_str(), nullptr, ImGuiTextFlags_NoWidthForLargeClippedText);
		PopStyleColor();

		if (i + 1 != text_parts.size())
			SameLine(0.F, 0.F);
	}
}
}
