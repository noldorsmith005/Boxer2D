#pragma once

#include "../math/vec2.hpp"
#include "../math/rect.hpp"
#include "../math/color.hpp"
#include "texture.hpp"
#include "camera.hpp"
#include "sprite.hpp"

#include <SDL3/SDL.h>
#include <string>
#include <vector>
#include <memory>

namespace Boxer {

/**
 * @brief Configuration settings for initializing the Boxer Renderer and Window.
 */
struct RendererConfig {
    std::string title = "Boxer 2D Game Engine";
    int windowWidth = 1280;
    int windowHeight = 720;
    bool vsync = true;
    bool resizable = true;
    bool fullscreen = false;
    bool highDPI = true;

    // Optional logical presentation (resolution scaling)
    int logicalWidth = 0;   // 0 disables logical presentation
    int logicalHeight = 0;
    SDL_RendererLogicalPresentation logicalPresentation = SDL_LOGICAL_PRESENTATION_LETTERBOX;

    Color clearColor = Color(22, 27, 34); // Modern dark canvas default
    const char* rendererDriver = nullptr; // nullptr for SDL default best available
};

/**
 * @brief Main 2D Hardware-Accelerated Renderer class powered by SDL3.
 */
class Renderer {
public:
    Renderer() = default;
    explicit Renderer(const RendererConfig& config);
    ~Renderer();

    // Non-copyable, movable
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    Renderer(Renderer&& other) noexcept;
    Renderer& operator=(Renderer&& other) noexcept;

    // Lifecycle
    bool init(const RendererConfig& config = RendererConfig{});
    void shutdown();
    [[nodiscard]] bool isInitialized() const { return m_renderer != nullptr && m_window != nullptr; }

    // Frame Lifecycle
    void beginFrame();
    void clear(const Color& color);
    void clear();
    void endFrame();

    // Color & Blend State
    void setDrawColor(const Color& color);
    void setDrawColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255);
    [[nodiscard]] Color getDrawColor() const;
    void setBlendMode(SDL_BlendMode mode);
    [[nodiscard]] SDL_BlendMode getBlendMode() const;

    // Viewport, Clipping & Scaling
    void setViewport(const Rect& rect);
    void resetViewport();
    void setClipRect(const Rect& rect);
    void resetClipRect();
    void setLogicalPresentation(int w, int h, SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_LETTERBOX);
    void setScale(float scaleX, float scaleY);
    [[nodiscard]] Vec2 getScale() const;

    // 2D Camera Integration (World vs Screen Space)
    void setCamera(const Camera2D& camera);
    void resetCamera();
    [[nodiscard]] bool hasCamera() const { return m_useCamera; }
    [[nodiscard]] const Camera2D& getCamera() const { return m_camera; }
    [[nodiscard]] Vec2 screenToWorld(const Vec2& screenPos) const;
    [[nodiscard]] Vec2 worldToScreen(const Vec2& worldPos) const;

    // 2D Drawing Primitives: Points & Lines
    void drawPoint(float x, float y);
    void drawPoint(const Vec2& point);
    void drawPoints(const Vec2* points, size_t count);
    void drawPoints(const std::vector<Vec2>& points);

    void drawLine(float x1, float y1, float x2, float y2);
    void drawLine(const Vec2& start, const Vec2& end);
    void drawThickLine(const Vec2& start, const Vec2& end, float thickness);
    void drawLines(const Vec2* points, size_t count);
    void drawLines(const std::vector<Vec2>& points);

    // 2D Drawing Primitives: Rectangles
    void drawRect(float x, float y, float w, float h);
    void drawRect(const Rect& rect);
    void fillRect(float x, float y, float w, float h);
    void fillRect(const Rect& rect);
    void drawRoundedRect(const Rect& rect, float radius, int segments = 8);
    void fillRoundedRect(const Rect& rect, float radius, int segments = 8);

    // 2D Drawing Primitives: Circles & Ellipses
    void drawCircle(float centerX, float centerY, float radius, int segments = 36);
    void drawCircle(const Vec2& center, float radius, int segments = 36);
    void fillCircle(float centerX, float centerY, float radius, int segments = 36);
    void fillCircle(const Vec2& center, float radius, int segments = 36);
    void drawRing(const Vec2& center, float innerRadius, float outerRadius, int segments = 36);
    void drawEllipse(const Vec2& center, float rx, float ry, int segments = 36);
    void fillEllipse(const Vec2& center, float rx, float ry, int segments = 36);

    // 2D Drawing Primitives: Triangles & Polygons
    void drawTriangle(const Vec2& p1, const Vec2& p2, const Vec2& p3);
    void fillTriangle(const Vec2& p1, const Vec2& p2, const Vec2& p3);
    void fillTriangle(const Vec2& p1, const Vec2& p2, const Vec2& p3,
                      const Color& c1, const Color& c2, const Color& c3);
    void drawPolygon(const Vec2* points, size_t count);
    void drawPolygon(const std::vector<Vec2>& points);
    void fillPolygon(const Vec2* points, size_t count);
    void fillPolygon(const std::vector<Vec2>& points);

    // Advanced Mesh / Geometry Rendering
    void renderGeometry(const SDL_Vertex* vertices, int numVertices,
                        const int* indices = nullptr, int numIndices = 0,
                        SDL_Texture* texture = nullptr);

    // Texture Creation & Rendering
    [[nodiscard]] Texture createTexture(int width, int height,
                                        SDL_TextureAccess access = SDL_TEXTUREACCESS_STATIC);
    [[nodiscard]] Texture createTextureFromRGBA(int width, int height, const uint32_t* pixels);
    [[nodiscard]] Texture createCheckerboardTexture(int width, int height, int cellSize = 16,
                                                    const Color& c1 = Color(45, 52, 64),
                                                    const Color& c2 = Color(65, 75, 90));
    [[nodiscard]] Texture createCircleTexture(int radius, const Color& fillColor = Color::White(),
                                              const Color& outlineColor = Color::Transparent(),
                                              float outlineThickness = 0.0f);
    [[nodiscard]] Texture createGradientTexture(int width, int height,
                                                const Color& topColor, const Color& bottomColor);

    void drawTexture(const Texture& texture, float x, float y);
    void drawTexture(const Texture& texture, const Rect& dstRect);
    void drawTexture(const Texture& texture, const Rect& srcRect, const Rect& dstRect);
    void drawTextureRotated(const Texture& texture, const Rect& dstRect, double angleDegrees,
                            const Vec2* center = nullptr, SDL_FlipMode flip = SDL_FLIP_NONE);
    void drawTextureRotated(const Texture& texture, const Rect& srcRect, const Rect& dstRect,
                            double angleDegrees, const Vec2* center = nullptr, SDL_FlipMode flip = SDL_FLIP_NONE);

    // Sprite & Animated Sprite Rendering
    void drawSprite(const Sprite& sprite);
    void drawSprite(const AnimatedSprite& animatedSprite);
    void drawSprite(const Texture& texture, const Vec2& position, const Color& tint = Color::White());
    void drawSprite(const Texture& texture, const Rect& srcRect, const Rect& dstRect,
                    double angleDegrees = 0.0, const Vec2* pivot = nullptr,
                    SDL_FlipMode flip = SDL_FLIP_NONE, const Color& tint = Color::White());
    void drawSprite(const Texture& texture, const Vec2& position, const Vec2& size,
                    double angleDegrees = 0.0, const Vec2& normalizedPivot = Vec2{0.5f, 0.5f},
                    SDL_FlipMode flip = SDL_FLIP_NONE, const Color& tint = Color::White());

    // Debug Text Rendering
    void drawDebugText(const std::string& text, float x, float y, float scale = 1.0f);
    void drawDebugText(const std::string& text, const Vec2& pos, float scale = 1.0f);

    // World Rendering
    void drawWorld(const class World& world, bool renderDebugCollisionField = false);

    // Window & Output Properties
    [[nodiscard]] SDL_Window* getNativeWindow() const { return m_window; }
    [[nodiscard]] SDL_Renderer* getNativeRenderer() const { return m_renderer; }
    [[nodiscard]] int getWindowWidth() const;
    [[nodiscard]] int getWindowHeight() const;
    [[nodiscard]] Vec2 getWindowSize() const;
    [[nodiscard]] Vec2 getRenderOutputSize() const;
    [[nodiscard]] Vec2 getLogicalSize() const;
    [[nodiscard]] Vec2 getViewportSize() const;
    [[nodiscard]] int getViewportWidth() const;
    [[nodiscard]] int getViewportHeight() const;
    bool convertEvent(SDL_Event& event);
    void setWindowTitle(const std::string& title);
    void setVSync(bool enabled);
    [[nodiscard]] bool getVSync() const;

private:
    [[nodiscard]] Vec2 transformPoint(const Vec2& point) const;
    [[nodiscard]] Rect transformRect(const Rect& rect) const;

    SDL_Window* m_window = nullptr;
    SDL_Renderer* m_renderer = nullptr;
    RendererConfig m_config;

    Color m_currentColor = Color::White();
    Camera2D m_camera;
    bool m_useCamera = false;
    bool m_ownsSDL = false;
};

} // namespace Boxer
