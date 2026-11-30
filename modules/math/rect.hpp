#pragma once

#include "vec2.hpp"
#include <SDL3/SDL.h>
#include <algorithm>

namespace Boxer {

/**
 * @brief 2D Rectangle representation using float coordinates and dimensions.
 */
struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    constexpr Rect() = default;
    constexpr Rect(float x, float y, float w, float h) : x(x), y(y), w(w), h(h) {}
    constexpr Rect(const Vec2& position, const Vec2& size) : x(position.x), y(position.y), w(size.x), h(size.y) {}

    // SDL3 conversions
    [[nodiscard]] constexpr SDL_FRect toSDL() const {
        return SDL_FRect{x, y, w, h};
    }

    [[nodiscard]] constexpr SDL_Rect toSDLInt() const {
        return SDL_Rect{
            static_cast<int>(x),
            static_cast<int>(y),
            static_cast<int>(w),
            static_cast<int>(h)
        };
    }

    [[nodiscard]] static constexpr Rect fromSDL(const SDL_FRect& r) {
        return Rect{r.x, r.y, r.w, r.h};
    }

    [[nodiscard]] static constexpr Rect fromSDL(const SDL_Rect& r) {
        return Rect{
            static_cast<float>(r.x),
            static_cast<float>(r.y),
            static_cast<float>(r.w),
            static_cast<float>(r.h)
        };
    }

    // Accessors
    [[nodiscard]] constexpr float left() const { return x; }
    [[nodiscard]] constexpr float right() const { return x + w; }
    [[nodiscard]] constexpr float top() const { return y; }
    [[nodiscard]] constexpr float bottom() const { return y + h; }

    [[nodiscard]] constexpr Vec2 position() const { return Vec2{x, y}; }
    [[nodiscard]] constexpr Vec2 size() const { return Vec2{w, h}; }
    [[nodiscard]] constexpr Vec2 center() const { return Vec2{x + w * 0.5f, y + h * 0.5f}; }

    // Geometric queries
    [[nodiscard]] constexpr bool contains(const Vec2& pt) const {
        return (pt.x >= x && pt.x <= (x + w) && pt.y >= y && pt.y <= (y + h));
    }

    [[nodiscard]] constexpr bool contains(float px, float py) const {
        return (px >= x && px <= (x + w) && py >= y && py <= (y + h));
    }

    [[nodiscard]] constexpr bool intersects(const Rect& other) const {
        return !(x + w < other.x || other.x + other.w < x ||
                 y + h < other.y || other.y + other.h < y);
    }

    [[nodiscard]] Rect intersection(const Rect& other) const {
        float minX = std::max(x, other.x);
        float maxX = std::min(x + w, other.x + other.w);
        float minY = std::max(y, other.y);
        float maxY = std::min(y + h, other.y + other.h);

        if (minX < maxX && minY < maxY) {
            return Rect{minX, minY, maxX - minX, maxY - minY};
        }
        return Rect{0.0f, 0.0f, 0.0f, 0.0f};
    }

    [[nodiscard]] constexpr Rect expanded(float amount) const {
        return Rect{x - amount, y - amount, w + amount * 2.0f, h + amount * 2.0f};
    }

    [[nodiscard]] constexpr Rect translated(const Vec2& offset) const {
        return Rect{x + offset.x, y + offset.y, w, h};
    }

    [[nodiscard]] constexpr Rect scaled(float scaleFactor) const {
        return Rect{x, y, w * scaleFactor, h * scaleFactor};
    }

    constexpr bool operator==(const Rect& rhs) const {
        return x == rhs.x && y == rhs.y && w == rhs.w && h == rhs.h;
    }

    constexpr bool operator!=(const Rect& rhs) const {
        return !(*this == rhs);
    }
};

} // namespace Boxer
