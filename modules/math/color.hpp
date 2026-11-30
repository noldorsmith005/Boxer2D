#pragma once

#include <SDL3/SDL.h>
#include <cstdint>
#include <algorithm>

namespace Boxer {

/**
 * @brief RGBA Color representation supporting 8-bit integers, normalized floats, hex codes, and SDL conversions.
 */
struct Color {
    uint8_t r = 255;
    uint8_t g = 255;
    uint8_t b = 255;
    uint8_t a = 255;

    constexpr Color() = default;
    constexpr Color(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) : r(r), g(g), b(b), a(a) {}

    // Factory for normalized float color (0.0f - 1.0f)
    [[nodiscard]] static constexpr Color fromFloat(float rf, float gf, float bf, float af = 1.0f) {
        return Color{
            static_cast<uint8_t>(std::clamp(rf, 0.0f, 1.0f) * 255.0f + 0.5f),
            static_cast<uint8_t>(std::clamp(gf, 0.0f, 1.0f) * 255.0f + 0.5f),
            static_cast<uint8_t>(std::clamp(bf, 0.0f, 1.0f) * 255.0f + 0.5f),
            static_cast<uint8_t>(std::clamp(af, 0.0f, 1.0f) * 255.0f + 0.5f)
        };
    }

    // Factory for Hex code (e.g. 0xFF5733FF or 0x00FF00)
    [[nodiscard]] static constexpr Color fromHex(uint32_t hexRGBA, bool hasAlpha = true) {
        if (hasAlpha) {
            return Color{
                static_cast<uint8_t>((hexRGBA >> 24) & 0xFF),
                static_cast<uint8_t>((hexRGBA >> 16) & 0xFF),
                static_cast<uint8_t>((hexRGBA >> 8) & 0xFF),
                static_cast<uint8_t>(hexRGBA & 0xFF)
            };
        } else {
            return Color{
                static_cast<uint8_t>((hexRGBA >> 16) & 0xFF),
                static_cast<uint8_t>((hexRGBA >> 8) & 0xFF),
                static_cast<uint8_t>(hexRGBA & 0xFF),
                static_cast<uint8_t>(255)
            };
        }
    }

    // SDL3 conversions
    [[nodiscard]] constexpr SDL_Color toSDL() const {
        return SDL_Color{r, g, b, a};
    }

    [[nodiscard]] constexpr SDL_FColor toSDLFloat() const {
        return SDL_FColor{r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f};
    }

    [[nodiscard]] static constexpr Color fromSDL(const SDL_Color& c) {
        return Color{c.r, c.g, c.b, c.a};
    }

    [[nodiscard]] static constexpr Color fromSDLFloat(const SDL_FColor& c) {
        return fromFloat(c.r, c.g, c.b, c.a);
    }

    // Normalized float components
    [[nodiscard]] constexpr float rFloat() const { return r / 255.0f; }
    [[nodiscard]] constexpr float gFloat() const { return g / 255.0f; }
    [[nodiscard]] constexpr float bFloat() const { return b / 255.0f; }
    [[nodiscard]] constexpr float aFloat() const { return a / 255.0f; }

    [[nodiscard]] constexpr uint32_t toRGBA32() const {
        return (static_cast<uint32_t>(r) << 24) |
               (static_cast<uint32_t>(g) << 16) |
               (static_cast<uint32_t>(b) << 8)  |
               static_cast<uint32_t>(a);
    }

    // Utilities
    [[nodiscard]] constexpr Color withAlpha(uint8_t newAlpha) const {
        return Color{r, g, b, newAlpha};
    }

    [[nodiscard]] constexpr Color withAlphaFloat(float newAlpha) const {
        return Color{r, g, b, static_cast<uint8_t>(std::clamp(newAlpha, 0.0f, 1.0f) * 255.0f + 0.5f)};
    }

    [[nodiscard]] constexpr Color lerp(const Color& target, float t) const {
        t = std::clamp(t, 0.0f, 1.0f);
        return Color{
            static_cast<uint8_t>(r + (target.r - r) * t),
            static_cast<uint8_t>(g + (target.g - g) * t),
            static_cast<uint8_t>(b + (target.b - b) * t),
            static_cast<uint8_t>(a + (target.a - a) * t)
        };
    }

    constexpr bool operator==(const Color& rhs) const {
        return r == rhs.r && g == rhs.g && b == rhs.b && a == rhs.a;
    }

    constexpr bool operator!=(const Color& rhs) const {
        return !(*this == rhs);
    }

    // Color Palette Presets
    static constexpr Color Transparent()    { return Color{0, 0, 0, 0}; }
    static constexpr Color White()          { return Color{255, 255, 255, 255}; }
    static constexpr Color Black()          { return Color{0, 0, 0, 255}; }
    static constexpr Color Red()            { return Color{235, 64, 52, 255}; }
    static constexpr Color Green()          { return Color{46, 204, 113, 255}; }
    static constexpr Color Blue()           { return Color{52, 152, 219, 255}; }
    static constexpr Color Yellow()         { return Color{241, 196, 15, 255}; }
    static constexpr Color Orange()         { return Color{230, 126, 34, 255}; }
    static constexpr Color Purple()         { return Color{155, 89, 182, 255}; }
    static constexpr Color Cyan()           { return Color{26, 188, 156, 255}; }
    static constexpr Color Magenta()        { return Color{232, 67, 147, 255}; }
    static constexpr Color Pink()           { return Color{253, 121, 168, 255}; }
    static constexpr Color Gray()           { return Color{127, 140, 141, 255}; }
    static constexpr Color LightGray()      { return Color{189, 195, 199, 255}; }
    static constexpr Color DarkGray()       { return Color{44, 62, 80, 255}; }
    static constexpr Color Slate()          { return Color{30, 39, 46, 255}; }
    static constexpr Color BackgroundDark() { return Color{18, 22, 28, 255}; }
    static constexpr Color CornflowerBlue() { return Color{100, 149, 237, 255}; }
    static constexpr Color Gold()           { return Color{255, 215, 0, 255}; }
    static constexpr Color Teal()           { return Color{0, 128, 128, 255}; }
    static constexpr Color Crimson()        { return Color{220, 20, 60, 255}; }
};

} // namespace Boxer
