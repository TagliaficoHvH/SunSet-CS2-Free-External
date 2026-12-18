//
// Created by n08i40k on 10.04.2024.
//
#include <imgui.h>
#include <imgui_internal.h>

#include <string>
#include <mutex>
#include <atomic>

#ifndef PRODUCT_H
#define PRODUCT_H

enum INJECT_STATUSES {
	NONE = 0, INJECTION, SUCCES, FAILED
};

struct LaunchProgressInfo {
	std::atomic<float> progress{ 0.0f };
	std::string stage_text;
	std::mutex mtx;

	void Set(float p, const std::string& text) {
		progress.store(p);
		std::lock_guard<std::mutex> lk(mtx);
		stage_text = text;
	}

	void SetProgress(float p) {
		progress.store(p);
	}

	void Reset() {
		progress.store(0.0f);
		std::lock_guard<std::mutex> lk(mtx);
		stage_text.clear();
	}

	float GetProgress() {
		return progress.load();
	}

	std::string GetText() {
		std::lock_guard<std::mutex> lk(mtx);
		return stage_text;
	}
};

extern LaunchProgressInfo g_LaunchProgress;

namespace ImGui {
bool Product(const char* label, ImTextureID texture_id, int status, const char* subscribe, const char* last_update, const char* last_launch, const char* status_text = nullptr, bool has_subscription = true, ImTextureID gray_texture_id = nullptr);
bool GradientBlock(const char* label, const char* value);
bool LoadingButton(const char* label, const ImVec2& size_arg, INJECT_STATUSES status, ImGuiButtonFlags flags = 0, bool disabled = false);
bool MainImage(const char* label, ImTextureID texture_id, float next_delta);
bool MiniImage(const char* label, ImTextureID texture_id,  int *v, int number);
void RenderLaunchProgressBar(float bar_width, INJECT_STATUSES status);
void DrawPadlock(ImDrawList* drawList, ImVec2 center, float scale, float alpha = 1.0f, ImU32 color = IM_COL32(255, 255, 255, 255));
}

inline int rotation_start_index;
inline void ImRotateStart()
{
	rotation_start_index = ImGui::GetForegroundDrawList()->VtxBuffer.Size;
}

inline ImVec2 ImRotationCenter()
{
	ImVec2 l(FLT_MAX, FLT_MAX), u(-FLT_MAX, -FLT_MAX); // bounds

	const auto& buf = ImGui::GetForegroundDrawList()->VtxBuffer;
	for (int i = rotation_start_index; i < buf.Size; i++)
		l = ImMin(l, buf[i].pos), u = ImMax(u, buf[i].pos);

	return ImVec2((l.x + u.x) / 2, (l.y + u.y) / 2); // or use _ClipRectStack?
}


inline void ImRotateEnd(float rad, ImVec2 center = ImRotationCenter())
{
	float s = sin(rad), c = cos(rad);
	center = ImRotate(center, s, c) - center;

	auto& buf = ImGui::GetForegroundDrawList()->VtxBuffer;
	for (int i = rotation_start_index; i < buf.Size; i++)
		buf[i].pos = ImRotate(buf[i].pos, s, c) - center;
}

#endif //PRODUCT_H
