#pragma once

#include "../../cs/memory/memory.h"
#include "../../cs/render/render.h"
#include "../../ImGui/imgui.h"
#include "../../cs/vectors/vector.h"
#include "../../cs/vectors/view_matrix.hpp"
#include "../../cs/weapon_index.h"
#include "../../cs/bone.hpp"
#include "../../cs/settings/Settings.h"

#include <cmath>

inline ImVec4 GetRainbowColor(float speed) {
    float time = static_cast<float>(ImGui::GetTime()) * speed;
    return ImVec4(
        0.5f + 0.5f * sinf(time + 0.0f),
        0.5f + 0.5f * sinf(time + 2.0f),
        0.5f + 0.5f * sinf(time + 4.0f),
        1.0f
    );
}

inline ImVec4 GetPulseColor(float speed, const ImVec4& baseColor) {
    float time = static_cast<float>(ImGui::GetTime()) * speed;
    float pulse = (sinf(time) + 1.0f) / 2.0f;
    return ImVec4(
        baseColor.x * pulse,
        baseColor.y * pulse,
        baseColor.z * pulse,
        baseColor.w
    );
}

inline RGBs GetColorForMode(int colorMode, float speed, const RGBs& staticColor) {
    switch (colorMode) {
    case Rainbow: {
        ImVec4 c = GetRainbowColor(speed);
        return { c.x, c.y, c.z };
    }
    case Pulse: {
        ImVec4 c = GetPulseColor(speed, ImVec4(staticColor.r, staticColor.g, staticColor.b, 1.0f));
        return { c.x, c.y, c.z };
    }
    case Static:
    default:
        return staticColor;
    }
}

void ESP(Memory& mem, std::uintptr_t client);
void DroppedWeaponESP(Memory& mem, std::uintptr_t client);
void DrawOutOfFovArrow(const Vector3& enemyPos, const Vector3& localPos, const Vector3& localViewAngles, const view_matrix_t& viewMatrix, const RGBs& color);

// New ESP features
void DrawEnemyFovIndicator(const Vector3& headPos, const Vector3& viewAngles, const view_matrix_t& view_matrix, const RGBs& color, float length, float thickness);
void DrawMovementPrediction(const Vector3& origin, const Vector3& velocity, const view_matrix_t& view_matrix, const RGBs& color, float predictionTime, float thickness);
void Draw3DBox(const Vector3& origin, float height, float width, const view_matrix_t& view_matrix, const RGBs& color, float thickness);