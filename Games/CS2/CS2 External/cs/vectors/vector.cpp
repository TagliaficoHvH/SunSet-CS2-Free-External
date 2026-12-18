#include "vector.hpp"
#include "view_matrix.hpp"
#include "../settings/Settings.h"

constexpr Vector Vector::operator-(const Vector& other) const noexcept
{
    return Vector{ x - other.x, y - other.y, z - other.z };
}

constexpr Vector Vector::operator+(const Vector& other) const noexcept
{
    return Vector{ x + other.x, y + other.y, z + other.z };
}

constexpr Vector Vector::operator/(const float factor) const noexcept
{
    return Vector{ x / factor, y / factor, z / factor };
}

constexpr Vector Vector::operator*(const float factor) const noexcept
{
    return Vector{ x * factor, y * factor, z * factor };
}

const bool Vector::world_to_screen(view_matrix_t vm, Vector& in, Vector& out)
{
    out.x = vm[0][0] * in.x + vm[0][1] * in.y + vm[0][2] * in.z + vm[0][3];
    out.y = vm[1][0] * in.x + vm[1][1] * in.y + vm[1][2] * in.z + vm[1][3];

    float width = vm[3][0] * in.x + vm[3][1] * in.y + vm[3][2] * in.z + vm[3][3];

    if (width < 0.01f) {
        return false;
    }

    float inverseWidth = 1.f / width;

    out.x *= inverseWidth;
    out.y *= inverseWidth;

    float x = g_Settings.screen.width / 2;
    float y = g_Settings.screen.height / 2;

    x += 0.5f * out.x * g_Settings.screen.width + 0.5f;
    y -= 0.5f * out.y * g_Settings.screen.height + 0.5f;

    out.x = x;
    out.y = y;

    return true;
}

const bool Vector::IsZero() {
    return x == 0.0f && y == 0.0f && z == 0.0f;
}