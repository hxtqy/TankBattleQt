#pragma once

#include <cmath>

namespace tank::core {

struct Vec2 {
    double x = 0.0;
    double y = 0.0;

    constexpr Vec2 &operator+=(const Vec2 &other)
    {
        x += other.x;
        y += other.y;
        return *this;
    }

    constexpr Vec2 &operator-=(const Vec2 &other)
    {
        x -= other.x;
        y -= other.y;
        return *this;
    }

    constexpr Vec2 &operator*=(double scalar)
    {
        x *= scalar;
        y *= scalar;
        return *this;
    }

    constexpr Vec2 &operator/=(double scalar)
    {
        x /= scalar;
        y /= scalar;
        return *this;
    }
};

constexpr Vec2 operator+(Vec2 lhs, const Vec2 &rhs)
{
    return lhs += rhs;
}

constexpr Vec2 operator-(Vec2 lhs, const Vec2 &rhs)
{
    return lhs -= rhs;
}

constexpr Vec2 operator-(const Vec2 &value)
{
    return {-value.x, -value.y};
}

constexpr Vec2 operator*(Vec2 value, double scalar)
{
    return value *= scalar;
}

constexpr Vec2 operator*(double scalar, Vec2 value)
{
    return value *= scalar;
}

constexpr Vec2 operator/(Vec2 value, double scalar)
{
    return value /= scalar;
}

constexpr double dot(const Vec2 &lhs, const Vec2 &rhs)
{
    return lhs.x * rhs.x + lhs.y * rhs.y;
}

constexpr double lengthSquared(const Vec2 &value)
{
    return dot(value, value);
}

inline double length(const Vec2 &value)
{
    return std::sqrt(lengthSquared(value));
}

inline Vec2 normalized(const Vec2 &value, double epsilon = 1e-9)
{
    const double len = length(value);
    if (len <= epsilon) {
        return {};
    }
    return value / len;
}

// Axis-aligned wall rectangle in world pixels (top-left origin).
struct WallRect {
    double x = 0.0;
    double y = 0.0;
    double w = 0.0;
    double h = 0.0;
};

} // namespace tank::core
