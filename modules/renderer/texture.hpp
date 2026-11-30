#pragma once

#include "../math/vec2.hpp"
#include "../math/rect.hpp"
#include "../math/color.hpp"
#include <SDL3/SDL.h>
#include <cstdint>
#include <vector>

namespace Boxer {

/**
 * @brief RAII wrapper for SDL3 GPU textures.
 */
class Texture {
public:
    Texture() = default;
    Texture(SDL_Texture* nativeTexture, int width, int height);
    ~Texture();

    // Non-copyable, move-only
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;
    Texture(Texture&& other) noexcept;
    Texture& operator=(Texture&& other) noexcept;

    // Queries
    [[nodiscard]] bool isValid() const { return m_texture != nullptr; }
    [[nodiscard]] int getWidth() const { return m_width; }
    [[nodiscard]] int getHeight() const { return m_height; }
    [[nodiscard]] Vec2 getSize() const { return Vec2{static_cast<float>(m_width), static_cast<float>(m_height)}; }
    [[nodiscard]] Rect getBounds() const { return Rect{0.0f, 0.0f, static_cast<float>(m_width), static_cast<float>(m_height)}; }
    [[nodiscard]] SDL_Texture* getNative() const { return m_texture; }

    // Manipulation
    bool updatePixels(const void* pixels, int pitch = 0);
    void setAlpha(uint8_t alpha);
    void setColorMod(const Color& color);
    void setBlendMode(SDL_BlendMode mode);
    void setScaleMode(SDL_ScaleMode mode);
    void destroy();

    // Factory methods
    static Texture create(SDL_Renderer* renderer, int width, int height,
                          SDL_TextureAccess access = SDL_TEXTUREACCESS_STATIC,
                          SDL_PixelFormat format = SDL_PIXELFORMAT_RGBA8888);

    static Texture createFromRGBA(SDL_Renderer* renderer, int width, int height, const uint32_t* pixels);

    static Texture createCheckerboard(SDL_Renderer* renderer, int width, int height,
                                      int cellSize = 16,
                                      const Color& c1 = Color(45, 52, 64),
                                      const Color& c2 = Color(65, 75, 90));

    static Texture createCircle(SDL_Renderer* renderer, int radius,
                                const Color& fillColor = Color::White(),
                                const Color& outlineColor = Color::Transparent(),
                                float outlineThickness = 0.0f);

    static Texture createGradient(SDL_Renderer* renderer, int width, int height,
                                  const Color& topColor, const Color& bottomColor);

    static Texture createCoinSpriteSheet(SDL_Renderer* renderer, int frameWidth = 32, int frameHeight = 32, int frameCount = 6);

    static Texture createShipSprite(SDL_Renderer* renderer, int width = 48, int height = 48);

private:
    SDL_Texture* m_texture = nullptr;
    int m_width = 0;
    int m_height = 0;
};

} // namespace Boxer
