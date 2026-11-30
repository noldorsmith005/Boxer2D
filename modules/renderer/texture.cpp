#include "texture.hpp"
#include <iostream>
#include <cmath>

namespace Boxer {

Texture::Texture(SDL_Texture* nativeTexture, int width, int height)
    : m_texture(nativeTexture), m_width(width), m_height(height) {}

Texture::~Texture() {
    destroy();
}

Texture::Texture(Texture&& other) noexcept
    : m_texture(other.m_texture), m_width(other.m_width), m_height(other.m_height) {
    other.m_texture = nullptr;
    other.m_width = 0;
    other.m_height = 0;
}

Texture& Texture::operator=(Texture&& other) noexcept {
    if (this != &other) {
        destroy();
        m_texture = other.m_texture;
        m_width = other.m_width;
        m_height = other.m_height;
        other.m_texture = nullptr;
        other.m_width = 0;
        other.m_height = 0;
    }
    return *this;
}

void Texture::destroy() {
    if (m_texture) {
        SDL_DestroyTexture(m_texture);
        m_texture = nullptr;
    }
    m_width = 0;
    m_height = 0;
}

bool Texture::updatePixels(const void* pixels, int pitch) {
    if (!m_texture || !pixels) return false;
    if (pitch <= 0) {
        pitch = m_width * 4; // Assuming 32-bit RGBA
    }
    return SDL_UpdateTexture(m_texture, nullptr, pixels, pitch);
}

void Texture::setAlpha(uint8_t alpha) {
    if (m_texture) {
        SDL_SetTextureAlphaMod(m_texture, alpha);
    }
}

void Texture::setColorMod(const Color& color) {
    if (m_texture) {
        SDL_SetTextureColorMod(m_texture, color.r, color.g, color.b);
    }
}

void Texture::setBlendMode(SDL_BlendMode mode) {
    if (m_texture) {
        SDL_SetTextureBlendMode(m_texture, mode);
    }
}

void Texture::setScaleMode(SDL_ScaleMode mode) {
    if (m_texture) {
        SDL_SetTextureScaleMode(m_texture, mode);
    }
}

Texture Texture::create(SDL_Renderer* renderer, int width, int height,
                        SDL_TextureAccess access, SDL_PixelFormat format) {
    if (!renderer || width <= 0 || height <= 0) {
        return Texture{};
    }

    SDL_Texture* tex = SDL_CreateTexture(renderer, format, access, width, height);
    if (!tex) {
        std::cerr << "[Boxer::Texture] Failed to create SDL_Texture: " << SDL_GetError() << std::endl;
        return Texture{};
    }

    // Default to blend mode enabled
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);

    return Texture{tex, width, height};
}

Texture Texture::createFromRGBA(SDL_Renderer* renderer, int width, int height, const uint32_t* pixels) {
    if (!renderer || width <= 0 || height <= 0 || !pixels) {
        return Texture{};
    }

    SDL_Texture* tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STATIC, width, height);
    if (!tex) {
        std::cerr << "[Boxer::Texture] Failed to create RGBA texture: " << SDL_GetError() << std::endl;
        return Texture{};
    }

    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    if (!SDL_UpdateTexture(tex, nullptr, pixels, width * sizeof(uint32_t))) {
        std::cerr << "[Boxer::Texture] Failed to update texture pixels: " << SDL_GetError() << std::endl;
        SDL_DestroyTexture(tex);
        return Texture{};
    }

    return Texture{tex, width, height};
}

Texture Texture::createCheckerboard(SDL_Renderer* renderer, int width, int height,
                                    int cellSize, const Color& c1, const Color& c2) {
    if (width <= 0 || height <= 0 || cellSize <= 0) return Texture{};

    std::vector<uint32_t> pixels(width * height);
    uint32_t rgba1 = c1.toRGBA32();
    uint32_t rgba2 = c2.toRGBA32();

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int cx = x / cellSize;
            int cy = y / cellSize;
            pixels[y * width + x] = ((cx + cy) % 2 == 0) ? rgba1 : rgba2;
        }
    }

    return createFromRGBA(renderer, width, height, pixels.data());
}

Texture Texture::createCircle(SDL_Renderer* renderer, int radius,
                              const Color& fillColor, const Color& outlineColor,
                              float outlineThickness) {
    if (radius <= 0) return Texture{};

    int size = radius * 2;
    std::vector<uint32_t> pixels(size * size, 0);

    float r = static_cast<float>(radius);
    float center = r - 0.5f;
    float innerR = (outlineThickness > 0.0f) ? (r - outlineThickness) : r;

    uint32_t fillRGBA = fillColor.toRGBA32();
    uint32_t outlineRGBA = outlineColor.toRGBA32();

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            float dx = x - center;
            float dy = y - center;
            float dist = std::sqrt(dx * dx + dy * dy);

            if (dist <= innerR) {
                pixels[y * size + x] = fillRGBA;
            } else if (dist <= r && outlineThickness > 0.0f) {
                pixels[y * size + x] = outlineRGBA;
            }
        }
    }

    return createFromRGBA(renderer, size, size, pixels.data());
}

Texture Texture::createGradient(SDL_Renderer* renderer, int width, int height,
                                const Color& topColor, const Color& bottomColor) {
    if (width <= 0 || height <= 0) return Texture{};

    std::vector<uint32_t> pixels(width * height);
    for (int y = 0; y < height; ++y) {
        float t = static_cast<float>(y) / static_cast<float>(height > 1 ? height - 1 : 1);
        Color rowColor = topColor.lerp(bottomColor, t);
        uint32_t rowRGBA = rowColor.toRGBA32();

        for (int x = 0; x < width; ++x) {
            pixels[y * width + x] = rowRGBA;
        }
    }

    return createFromRGBA(renderer, width, height, pixels.data());
}

Texture Texture::createCoinSpriteSheet(SDL_Renderer* renderer, int frameWidth, int frameHeight, int frameCount) {
    if (frameWidth <= 0 || frameHeight <= 0 || frameCount <= 0) return Texture{};

    int totalWidth = frameWidth * frameCount;
    int totalHeight = frameHeight;
    std::vector<uint32_t> pixels(totalWidth * totalHeight, 0);

    float centerY = frameHeight * 0.5f - 0.5f;
    float maxRadiusX = frameWidth * 0.42f;
    float radiusY = frameHeight * 0.42f;

    uint32_t goldMain = Color(255, 215, 0).toRGBA32();
    uint32_t goldEdge = Color(255, 240, 120).toRGBA32();
    uint32_t goldDark = Color(180, 140, 0).toRGBA32();

    for (int frame = 0; frame < frameCount; ++frame) {
        float angle = (3.14159265f * frame) / static_cast<float>(frameCount);
        float currentRadiusX = std::max(2.0f, maxRadiusX * std::abs(std::cos(angle)));
        float frameCenterX = frame * frameWidth + frameWidth * 0.5f - 0.5f;

        for (int y = 0; y < frameHeight; ++y) {
            for (int x = 0; x < frameWidth; ++x) {
                int globalX = frame * frameWidth + x;
                float dx = globalX - frameCenterX;
                float dy = y - centerY;

                float distNorm = (dx * dx) / (currentRadiusX * currentRadiusX) + (dy * dy) / (radiusY * radiusY);

                if (distNorm <= 1.0f) {
                    if (distNorm >= 0.75f) {
                        pixels[y * totalWidth + globalX] = goldEdge;
                    } else if (std::abs(dx) < currentRadiusX * 0.35f) {
                        pixels[y * totalWidth + globalX] = goldDark;
                    } else {
                        pixels[y * totalWidth + globalX] = goldMain;
                    }
                }
            }
        }
    }

    return createFromRGBA(renderer, totalWidth, totalHeight, pixels.data());
}

Texture Texture::createShipSprite(SDL_Renderer* renderer, int width, int height) {
    if (width <= 0 || height <= 0) return Texture{};

    std::vector<uint32_t> pixels(width * height, 0);
    uint32_t hullColor = Color(220, 230, 245).toRGBA32();
    uint32_t wingColor = Color(235, 64, 52).toRGBA32();
    uint32_t cockpitColor = Color(0, 195, 255).toRGBA32();
    uint32_t thrusterColor = Color(255, 140, 0).toRGBA32();

    float centerX = width * 0.5f - 0.5f;

    for (int y = 0; y < height; ++y) {
        float progress = static_cast<float>(y) / static_cast<float>(height);
        float hullHalfW = progress * (width * 0.35f);
        float wingHalfW = (progress > 0.45f) ? (progress - 0.45f) * (width * 0.9f) : 0.0f;

        for (int x = 0; x < width; ++x) {
            float dx = std::abs(x - centerX);

            // Main Hull
            if (dx <= hullHalfW && y >= height * 0.15f && y <= height * 0.85f) {
                pixels[y * width + x] = hullColor;
            }
            // Wings
            if (dx <= (hullHalfW + wingHalfW) && dx >= hullHalfW && y >= height * 0.55f && y <= height * 0.85f) {
                pixels[y * width + x] = wingColor;
            }
            // Cockpit
            if (dx <= hullHalfW * 0.45f && y >= height * 0.3f && y <= height * 0.52f) {
                pixels[y * width + x] = cockpitColor;
            }
            // Engine Thruster
            if (dx <= hullHalfW * 0.6f && y > height * 0.85f && y <= height * 0.98f) {
                pixels[y * width + x] = thrusterColor;
            }
        }
    }

    return createFromRGBA(renderer, width, height, pixels.data());
}

} // namespace Boxer
