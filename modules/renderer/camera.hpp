#pragma once

#include "../math/vec2.hpp"
#include "../math/rect.hpp"
#include <cmath>

namespace Boxer {

/**
 * @brief 2D Camera supporting panning, zooming, rotation, and screen/world coordinate transformations.
 */
struct Camera2D {
    Vec2 position = {0.0f, 0.0f};  // Target position in world space
    Vec2 offset   = {0.0f, 0.0f};  // Screen anchor offset (typically screen center: width/2, height/2)
    float zoom    = 1.0f;          // Zoom level (1.0 = 100%, 2.0 = 200%, etc.)
    float rotation = 0.0f;         // Rotation angle in degrees

    constexpr Camera2D() = default;
    constexpr Camera2D(const Vec2& position, const Vec2& offset, float zoom = 1.0f, float rotation = 0.0f)
        : position(position), offset(offset), zoom(zoom), rotation(rotation) {}

    /**
     * @brief Transforms world coordinates to screen pixel coordinates.
     */
    [[nodiscard]] Vec2 worldToScreen(const Vec2& worldPos) const {
        Vec2 delta = (worldPos - position) * zoom;
        if (std::abs(rotation) > 0.0001f) {
            float rad = rotation * (3.14159265358979323846f / 180.0f);
            delta = delta.rotated(rad);
        }
        return delta + offset;
    }

    /**
     * @brief Transforms screen pixel coordinates to world coordinates.
     */
    [[nodiscard]] Vec2 screenToWorld(const Vec2& screenPos) const {
        Vec2 delta = screenPos - offset;
        if (std::abs(rotation) > 0.0001f) {
            float rad = -rotation * (3.14159265358979323846f / 180.0f);
            delta = delta.rotated(rad);
        }
        if (std::abs(zoom) > 0.00001f) {
            delta = delta / zoom;
        }
        return delta + position;
    }

    /**
     * @brief Transforms a world-space rectangle to screen space.
     */
    [[nodiscard]] Rect worldToScreen(const Rect& worldRect) const {
        Vec2 screenTopLeft = worldToScreen(worldRect.position());
        return Rect{screenTopLeft.x, screenTopLeft.y, worldRect.w * zoom, worldRect.h * zoom};
    }

    /**
     * @brief Transforms a screen-space rectangle to world space.
     */
    [[nodiscard]] Rect screenToWorld(const Rect& screenRect) const {
        Vec2 worldTopLeft = screenToWorld(screenRect.position());
        float invZoom = (std::abs(zoom) > 0.00001f) ? (1.0f / zoom) : 1.0f;
        return Rect{worldTopLeft.x, worldTopLeft.y, screenRect.w * invZoom, screenRect.h * invZoom};
    }
};

} // namespace Boxer
