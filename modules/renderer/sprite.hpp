#pragma once

#include "texture.hpp"
#include "../math/vec2.hpp"
#include "../math/rect.hpp"
#include "../math/color.hpp"
#include <SDL3/SDL.h>
#include <vector>
#include <string>

namespace Boxer {

/**
 * @brief 2D Sprite holding a texture reference, source rectangle, transform properties, and tint.
 */
struct Sprite {
    const Texture* texture = nullptr;
    Rect sourceRect = {0.0f, 0.0f, 0.0f, 0.0f}; // Zero size means entire texture
    Vec2 position = {0.0f, 0.0f};
    Vec2 scale = {1.0f, 1.0f};
    Vec2 size = {0.0f, 0.0f};                   // Explicit size override (if > 0, ignores scale)
    Vec2 pivot = {0.5f, 0.5f};                  // Normalized pivot (0.5, 0.5 = center, 0, 0 = top-left)
    float rotation = 0.0f;                      // Degrees
    Color tint = Color::White();
    SDL_FlipMode flip = SDL_FLIP_NONE;

    Sprite() = default;
    explicit Sprite(const Texture* tex)
        : texture(tex) {
        if (tex && tex->isValid()) {
            sourceRect = Rect{0.0f, 0.0f, static_cast<float>(tex->getWidth()), static_cast<float>(tex->getHeight())};
        }
    }

    Sprite(const Texture* tex, const Rect& srcRect)
        : texture(tex), sourceRect(srcRect) {}

    Sprite(const Texture* tex, const Vec2& pos, const Color& tintColor = Color::White())
        : texture(tex), position(pos), tint(tintColor) {
        if (tex && tex->isValid()) {
            sourceRect = Rect{0.0f, 0.0f, static_cast<float>(tex->getWidth()), static_cast<float>(tex->getHeight())};
        }
    }

    [[nodiscard]] Rect getEffectiveSourceRect() const {
        if (sourceRect.w > 0.0f && sourceRect.h > 0.0f) {
            return sourceRect;
        }
        if (texture && texture->isValid()) {
            return Rect{0.0f, 0.0f, static_cast<float>(texture->getWidth()), static_cast<float>(texture->getHeight())};
        }
        return Rect{0.0f, 0.0f, 0.0f, 0.0f};
    }

    [[nodiscard]] Rect getDestRect() const {
        Rect src = getEffectiveSourceRect();
        float w = (size.x > 0.0f) ? size.x : (src.w * scale.x);
        float h = (size.y > 0.0f) ? size.y : (src.h * scale.y);
        float x = position.x - pivot.x * w;
        float y = position.y - pivot.y * h;
        return Rect{x, y, w, h};
    }

    [[nodiscard]] Vec2 getPivotPoint() const {
        Rect dst = getDestRect();
        return Vec2{pivot.x * dst.w, pivot.y * dst.h};
    }
};

/**
 * @brief Represents a named animation frame sequence.
 */
struct Animation {
    std::string name;
    std::vector<Rect> frames;
    float frameDuration = 0.1f; // Duration per frame in seconds
    bool loop = true;
};

/**
 * @brief Animated sprite managing playback of frame sequences over time.
 */
class AnimatedSprite {
public:
    AnimatedSprite() = default;
    explicit AnimatedSprite(const Texture* tex) : m_texture(tex) {}

    void setTexture(const Texture* tex) { m_texture = tex; }
    [[nodiscard]] const Texture* getTexture() const { return m_texture; }

    void addAnimation(const std::string& name, const std::vector<Rect>& frames, float frameDuration = 0.1f, bool loop = true) {
        m_animations.push_back(Animation{name, frames, frameDuration, loop});
        if (m_currentAnimIndex == -1) {
            play(name);
        }
    }

    void addGridAnimation(const std::string& name, int startFrame, int frameCount,
                          int frameWidth, int frameHeight, int columns,
                          float frameDuration = 0.1f, bool loop = true) {
        std::vector<Rect> frames;
        frames.reserve(frameCount);

        for (int i = 0; i < frameCount; ++i) {
            int frameIdx = startFrame + i;
            int col = frameIdx % columns;
            int row = frameIdx / columns;
            frames.push_back(Rect{
                static_cast<float>(col * frameWidth),
                static_cast<float>(row * frameHeight),
                static_cast<float>(frameWidth),
                static_cast<float>(frameHeight)
            });
        }

        addAnimation(name, frames, frameDuration, loop);
    }

    void play(const std::string& name) {
        for (size_t i = 0; i < m_animations.size(); ++i) {
            if (m_animations[i].name == name) {
                m_currentAnimIndex = static_cast<int>(i);
                m_currentFrameIndex = 0;
                m_timer = 0.0f;
                m_playing = true;
                return;
            }
        }
    }

    void pause()  { m_playing = false; }
    void resume() { m_playing = true; }
    void stop() {
        m_playing = false;
        m_currentFrameIndex = 0;
        m_timer = 0.0f;
    }

    void update(float dt) {
        if (!m_playing || m_currentAnimIndex < 0 || m_currentAnimIndex >= static_cast<int>(m_animations.size())) {
            return;
        }

        const auto& anim = m_animations[m_currentAnimIndex];
        if (anim.frames.empty() || anim.frameDuration <= 0.0f) return;

        m_timer += dt;
        while (m_timer >= anim.frameDuration) {
            m_timer -= anim.frameDuration;
            m_currentFrameIndex++;

            if (m_currentFrameIndex >= static_cast<int>(anim.frames.size())) {
                if (anim.loop) {
                    m_currentFrameIndex = 0;
                } else {
                    m_currentFrameIndex = static_cast<int>(anim.frames.size()) - 1;
                    m_playing = false;
                    break;
                }
            }
        }
    }

    [[nodiscard]] Sprite getCurrentSprite() const {
        Sprite s(m_texture);
        s.position = position;
        s.scale = scale;
        s.size = size;
        s.pivot = pivot;
        s.rotation = rotation;
        s.tint = tint;
        s.flip = flip;

        if (m_currentAnimIndex >= 0 && m_currentAnimIndex < static_cast<int>(m_animations.size())) {
            const auto& anim = m_animations[m_currentAnimIndex];
            if (!anim.frames.empty() && m_currentFrameIndex < static_cast<int>(anim.frames.size())) {
                s.sourceRect = anim.frames[m_currentFrameIndex];
            }
        }
        return s;
    }

    [[nodiscard]] bool isPlaying() const { return m_playing; }
    [[nodiscard]] int getCurrentFrameIndex() const { return m_currentFrameIndex; }

    Vec2 position = {0.0f, 0.0f};
    Vec2 scale = {1.0f, 1.0f};
    Vec2 size = {0.0f, 0.0f};
    Vec2 pivot = {0.5f, 0.5f};
    float rotation = 0.0f;
    Color tint = Color::White();
    SDL_FlipMode flip = SDL_FLIP_NONE;

private:
    const Texture* m_texture = nullptr;
    std::vector<Animation> m_animations;
    int m_currentAnimIndex = -1;
    int m_currentFrameIndex = 0;
    float m_timer = 0.0f;
    bool m_playing = false;
};

} // namespace Boxer
