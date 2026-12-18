// vector.hpp
#pragma once
#include <numbers>
#include <cmath>
#include <Windows.h>
#include "view_matrix.hpp"

class Vector
{
public:
    constexpr Vector(
        const float x = 0.f,
        const float y = 0.f,
        const float z = 0.f) noexcept :
        x(x), y(y), z(z) {
    }

    constexpr Vector operator-(const Vector& other) const noexcept;
    constexpr Vector operator+(const Vector& other) const noexcept;
    constexpr Vector operator/(const float factor) const noexcept;
    constexpr Vector operator*(const float factor) const noexcept;

    const static bool world_to_screen(view_matrix_t view_matrix, Vector& in, Vector& out);

    const bool IsZero();

    float x, y, z;
};