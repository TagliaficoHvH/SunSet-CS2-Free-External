#pragma once
#include <numbers>
#include <cmath>
#include <limits>
#include "view_matrix.hpp"
#include "../settings/Settings.h"

struct Vector3
{
    constexpr Vector3(
        const float x = 0.f,
        const float y = 0.f,
        const float z = 0.f) noexcept :
        x(x), y(y), z(z) {
    }

    constexpr Vector3 operator-(const Vector3& other) const noexcept
    {
        return Vector3{ x - other.x, y - other.y, z - other.z };
    }

    constexpr Vector3 operator+(const Vector3& other) const noexcept
    {
        return Vector3{ x + other.x, y + other.y, z + other.z };
    }

    constexpr Vector3 operator/(const float factor) const noexcept
    {
        return Vector3{ x / factor, y / factor, z / factor };
    }

    constexpr Vector3 operator*(const float factor) const noexcept
    {
        return Vector3{ x * factor, y * factor, z * factor };
    }

    Vector3 WTS(view_matrix_t matrix) const
    {
        float _x = matrix[0][0] * x + matrix[0][1] * y + matrix[0][2] * z + matrix[0][3];
        float _y = matrix[1][0] * x + matrix[1][1] * y + matrix[1][2] * z + matrix[1][3];

        float w = matrix[3][0] * x + matrix[3][1] * y + matrix[3][2] * z + matrix[3][3];

        if (w < 0.01f)
            return Vector3(0, 0, 0);

        float inv_w = 1.f / w;
        _x *= inv_w;
        _y *= inv_w;

        float x = g_Settings.screen.width / 2;
        float y = g_Settings.screen.height / 2;

        x += 0.5f * _x * g_Settings.screen.width + 0.5f;
        y -= 0.5f * _y * g_Settings.screen.height + 0.5f;

        return { x, y, w };
    }

    bool IsValid() const noexcept
    {
        return std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
    }

    float DistTo(const Vector3& other) const noexcept
    {
        float dx = x - other.x;
        float dy = y - other.y;
        float dz = z - other.z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    float x, y, z;
};