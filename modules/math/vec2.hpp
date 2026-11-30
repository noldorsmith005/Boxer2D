#pragma once

#include <SDL3/SDL.h>
#include <cmath>
#include <iostream>

namespace Boxer {

/**
 * @brief 2D Vector representation supporting float coordinates and standard vector operations.
 */
struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    constexpr Vec2() = default;
    constexpr Vec2(float x, float y) : x(x), y(y) {}
    constexpr explicit Vec2(float scalar) : x(scalar), y(scalar) {}

    // SDL3 conversions
    [[nodiscard]] constexpr SDL_FPoint toSDL() const {
        return SDL_FPoint{x, y};
    }

    [[nodiscard]] static constexpr Vec2 fromSDL(const SDL_FPoint& pt) {
        return Vec2{pt.x, pt.y};
    }

    // Vector arithmetic
    constexpr Vec2 operator+(const Vec2& rhs) const { return Vec2{x + rhs.x, y + rhs.y}; }
    constexpr Vec2 operator-(const Vec2& rhs) const { return Vec2{x - rhs.x, y - rhs.y}; }
    constexpr Vec2 operator*(float scalar) const { return Vec2{x * scalar, y * scalar}; }
    constexpr Vec2 operator*(const Vec2& rhs) const { return Vec2{x * rhs.x, y * rhs.y}; }
    constexpr Vec2 operator/(float scalar) const { return Vec2{x / scalar, y / scalar}; }
    constexpr Vec2 operator/(const Vec2& rhs) const { return Vec2{x / rhs.x, y / rhs.y}; }

    constexpr Vec2& operator+=(const Vec2& rhs) { x += rhs.x; y += rhs.y; return *this; }
    constexpr Vec2& operator-=(const Vec2& rhs) { x -= rhs.x; y -= rhs.y; return *this; }
    constexpr Vec2& operator*=(float scalar) { x *= scalar; y *= scalar; return *this; }
    constexpr Vec2& operator*=(const Vec2& rhs) { x *= rhs.x; y *= rhs.y; return *this; }
    constexpr Vec2& operator/=(float scalar) { x /= scalar; y /= scalar; return *this; }
    constexpr Vec2& operator/=(const Vec2& rhs) { x /= rhs.x; y /= rhs.y; return *this; }

    constexpr Vec2 operator-() const { return Vec2{-x, -y}; }

    constexpr bool operator==(const Vec2& rhs) const { return x == rhs.x && y == rhs.y; }
    constexpr bool operator!=(const Vec2& rhs) const { return !(*this == rhs); }

    // Geometric methods
    [[nodiscard]] float lengthSquared() const { return x * x + y * y; }
    [[nodiscard]] float length() const { return std::sqrt(lengthSquared()); }

    [[nodiscard]] Vec2 normalized() const {
        float len = length();
        if (len > 0.00001f) {
            return *this / len;
        }
        return Vec2{0.0f, 0.0f};
    }

    [[nodiscard]] constexpr float dot(const Vec2& rhs) const {
        return x * rhs.x + y * rhs.y;
    }

    [[nodiscard]] constexpr float cross(const Vec2& rhs) const {
        return x * rhs.y - y * rhs.x;
    }

    [[nodiscard]] float distanceTo(const Vec2& rhs) const {
        return (*this - rhs).length();
    }

    [[nodiscard]] float distanceSquaredTo(const Vec2& rhs) const {
        return (*this - rhs).lengthSquared();
    }

    [[nodiscard]] float angle() const {
        return std::atan2(y, x);
    }

    [[nodiscard]] Vec2 rotated(float radians) const {
        float cosA = std::cos(radians);
        float sinA = std::sin(radians);
        return Vec2{x * cosA - y * sinA, x * sinA + y * cosA};
    }

    [[nodiscard]] constexpr Vec2 lerp(const Vec2& target, float t) const {
        return Vec2{x + (target.x - x) * t, y + (target.y - y) * t};
    }

    // Static presets
    static constexpr Vec2 zero()  { return Vec2{0.0f, 0.0f}; }
    static constexpr Vec2 one()   { return Vec2{1.0f, 1.0f}; }
    static constexpr Vec2 up()    { return Vec2{0.0f, -1.0f}; }
    static constexpr Vec2 down()  { return Vec2{0.0f, 1.0f}; }
    static constexpr Vec2 left()  { return Vec2{-1.0f, 0.0f}; }
    static constexpr Vec2 right() { return Vec2{1.0f, 0.0f}; }
};

inline constexpr Vec2 operator*(float scalar, const Vec2& vec) {
    return vec * scalar;
}

using Point2D = Vec2;

} // namespace Boxer
