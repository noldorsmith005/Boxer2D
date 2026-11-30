#include "renderer.hpp"
#include "../physics/physics_engine.hpp"
#include <iostream>
#include <cmath>
#include <numbers>

namespace Boxer {

static constexpr float PI = 3.14159265358979323846f;

Renderer::Renderer(const RendererConfig& config) {
    init(config);
}

Renderer::~Renderer() {
    shutdown();
}

Renderer::Renderer(Renderer&& other) noexcept
    : m_window(other.m_window),
      m_renderer(other.m_renderer),
      m_config(std::move(other.m_config)),
      m_currentColor(other.m_currentColor),
      m_camera(other.m_camera),
      m_useCamera(other.m_useCamera),
      m_ownsSDL(other.m_ownsSDL) {
    other.m_window = nullptr;
    other.m_renderer = nullptr;
    other.m_ownsSDL = false;
}

Renderer& Renderer::operator=(Renderer&& other) noexcept {
    if (this != &other) {
        shutdown();
        m_window = other.m_window;
        m_renderer = other.m_renderer;
        m_config = std::move(other.m_config);
        m_currentColor = other.m_currentColor;
        m_camera = other.m_camera;
        m_useCamera = other.m_useCamera;
        m_ownsSDL = other.m_ownsSDL;

        other.m_window = nullptr;
        other.m_renderer = nullptr;
        other.m_ownsSDL = false;
    }
    return *this;
}

bool Renderer::init(const RendererConfig& config) {
    if (isInitialized()) {
        shutdown();
    }

    m_config = config;

    // Initialize SDL3 Video if not yet initialized
    if ((SDL_WasInit(SDL_INIT_VIDEO) & SDL_INIT_VIDEO) == 0) {
        if (!SDL_Init(SDL_INIT_VIDEO)) {
            std::cerr << "[Boxer::Renderer] Failed to initialize SDL Video: " << SDL_GetError() << std::endl;
            return false;
        }
        m_ownsSDL = true;
    }

    // Build window flags
    SDL_WindowFlags windowFlags = 0;
    if (m_config.resizable)   windowFlags |= SDL_WINDOW_RESIZABLE;
    if (m_config.fullscreen)  windowFlags |= SDL_WINDOW_FULLSCREEN;
    if (m_config.highDPI)     windowFlags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;

    m_window = SDL_CreateWindow(m_config.title.c_str(), m_config.windowWidth, m_config.windowHeight, windowFlags);
    if (!m_window) {
        std::cerr << "[Boxer::Renderer] Failed to create SDL Window: " << SDL_GetError() << std::endl;
        return false;
    }

    m_renderer = SDL_CreateRenderer(m_window, m_config.rendererDriver);
    if (!m_renderer) {
        std::cerr << "[Boxer::Renderer] Failed to create SDL Renderer: " << SDL_GetError() << std::endl;
        SDL_DestroyWindow(m_window);
        m_window = nullptr;
        return false;
    }

    // VSync setup
    setVSync(m_config.vsync);

    // Alpha blending by default
    SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);

    // Configure logical presentation to automatically scale for high-DPI (Retina) and window resizing
    if (m_config.logicalWidth <= 0 || m_config.logicalHeight <= 0) {
        m_config.logicalWidth = m_config.windowWidth;
        m_config.logicalHeight = m_config.windowHeight;
    }
    setLogicalPresentation(m_config.logicalWidth, m_config.logicalHeight, m_config.logicalPresentation);

    // Set initial clear color
    setDrawColor(m_config.clearColor);

    return true;
}

void Renderer::shutdown() {
    if (m_renderer) {
        SDL_DestroyRenderer(m_renderer);
        m_renderer = nullptr;
    }

    if (m_window) {
        SDL_DestroyWindow(m_window);
        m_window = nullptr;
    }

    if (m_ownsSDL) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        m_ownsSDL = false;
    }
}

void Renderer::beginFrame() {
    clear(m_config.clearColor);
}

void Renderer::clear(const Color& color) {
    if (!m_renderer) return;
    SDL_SetRenderDrawColor(m_renderer, color.r, color.g, color.b, color.a);
    SDL_RenderClear(m_renderer);
    // Restore current draw color
    SDL_SetRenderDrawColor(m_renderer, m_currentColor.r, m_currentColor.g, m_currentColor.b, m_currentColor.a);
}

void Renderer::clear() {
    clear(m_config.clearColor);
}

void Renderer::endFrame() {
    if (!m_renderer) return;
    SDL_RenderPresent(m_renderer);
}

void Renderer::setDrawColor(const Color& color) {
    m_currentColor = color;
    if (m_renderer) {
        SDL_SetRenderDrawColor(m_renderer, color.r, color.g, color.b, color.a);
    }
}

void Renderer::setDrawColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    setDrawColor(Color{r, g, b, a});
}

Color Renderer::getDrawColor() const {
    return m_currentColor;
}

void Renderer::setBlendMode(SDL_BlendMode mode) {
    if (m_renderer) {
        SDL_SetRenderDrawBlendMode(m_renderer, mode);
    }
}

SDL_BlendMode Renderer::getBlendMode() const {
    SDL_BlendMode mode = SDL_BLENDMODE_NONE;
    if (m_renderer) {
        SDL_GetRenderDrawBlendMode(m_renderer, &mode);
    }
    return mode;
}

void Renderer::setViewport(const Rect& rect) {
    if (m_renderer) {
        SDL_Rect r = rect.toSDLInt();
        SDL_SetRenderViewport(m_renderer, &r);
    }
}

void Renderer::resetViewport() {
    if (m_renderer) {
        SDL_SetRenderViewport(m_renderer, nullptr);
    }
}

void Renderer::setClipRect(const Rect& rect) {
    if (m_renderer) {
        SDL_Rect r = rect.toSDLInt();
        SDL_SetRenderClipRect(m_renderer, &r);
    }
}

void Renderer::resetClipRect() {
    if (m_renderer) {
        SDL_SetRenderClipRect(m_renderer, nullptr);
    }
}

void Renderer::setLogicalPresentation(int w, int h, SDL_RendererLogicalPresentation mode) {
    if (m_renderer) {
        SDL_SetRenderLogicalPresentation(m_renderer, w, h, mode);
    }
}

void Renderer::setScale(float scaleX, float scaleY) {
    if (m_renderer) {
        SDL_SetRenderScale(m_renderer, scaleX, scaleY);
    }
}

Vec2 Renderer::getScale() const {
    float sx = 1.0f, sy = 1.0f;
    if (m_renderer) {
        SDL_GetRenderScale(m_renderer, &sx, &sy);
    }
    return Vec2{sx, sy};
}

void Renderer::setCamera(const Camera2D& camera) {
    m_camera = camera;
    m_useCamera = true;
}

void Renderer::resetCamera() {
    m_useCamera = false;
}

Vec2 Renderer::screenToWorld(const Vec2& screenPos) const {
    return m_camera.screenToWorld(screenPos);
}

Vec2 Renderer::worldToScreen(const Vec2& worldPos) const {
    return m_camera.worldToScreen(worldPos);
}

Vec2 Renderer::transformPoint(const Vec2& point) const {
    return m_useCamera ? m_camera.worldToScreen(point) : point;
}

Rect Renderer::transformRect(const Rect& rect) const {
    return m_useCamera ? m_camera.worldToScreen(rect) : rect;
}

// 2D Drawing Primitives

void Renderer::drawPoint(float x, float y) {
    drawPoint(Vec2{x, y});
}

void Renderer::drawPoint(const Vec2& point) {
    if (!m_renderer) return;
    Vec2 p = transformPoint(point);
    SDL_RenderPoint(m_renderer, p.x, p.y);
}

void Renderer::drawPoints(const Vec2* points, size_t count) {
    if (!m_renderer || !points || count == 0) return;
    std::vector<SDL_FPoint> sdlPoints(count);
    for (size_t i = 0; i < count; ++i) {
        Vec2 p = transformPoint(points[i]);
        sdlPoints[i] = p.toSDL();
    }
    SDL_RenderPoints(m_renderer, sdlPoints.data(), static_cast<int>(count));
}

void Renderer::drawPoints(const std::vector<Vec2>& points) {
    drawPoints(points.data(), points.size());
}

void Renderer::drawLine(float x1, float y1, float x2, float y2) {
    drawLine(Vec2{x1, y1}, Vec2{x2, y2});
}

void Renderer::drawLine(const Vec2& start, const Vec2& end) {
    if (!m_renderer) return;
    Vec2 p1 = transformPoint(start);
    Vec2 p2 = transformPoint(end);
    SDL_RenderLine(m_renderer, p1.x, p1.y, p2.x, p2.y);
}

void Renderer::drawThickLine(const Vec2& start, const Vec2& end, float thickness) {
    if (!m_renderer) return;
    if (thickness <= 1.5f) {
        drawLine(start, end);
        return;
    }

    Vec2 diff = end - start;
    float len = diff.length();
    if (len < 0.0001f) {
        fillCircle(start, thickness * 0.5f);
        return;
    }

    float halfThick = thickness * 0.5f;
    Vec2 normal = Vec2{-diff.y, diff.x} * (halfThick / len);

    Vec2 p1 = start + normal;
    Vec2 p2 = end + normal;
    Vec2 p3 = end - normal;
    Vec2 p4 = start - normal;

    fillTriangle(p1, p2, p3);
    fillTriangle(p1, p3, p4);
    fillCircle(start, halfThick);
    fillCircle(end, halfThick);
}

void Renderer::drawLines(const Vec2* points, size_t count) {
    if (!m_renderer || !points || count < 2) return;
    std::vector<SDL_FPoint> sdlPoints(count);
    for (size_t i = 0; i < count; ++i) {
        Vec2 p = transformPoint(points[i]);
        sdlPoints[i] = p.toSDL();
    }
    SDL_RenderLines(m_renderer, sdlPoints.data(), static_cast<int>(count));
}

void Renderer::drawLines(const std::vector<Vec2>& points) {
    drawLines(points.data(), points.size());
}

void Renderer::drawRect(float x, float y, float w, float h) {
    drawRect(Rect{x, y, w, h});
}

void Renderer::drawRect(const Rect& rect) {
    if (!m_renderer) return;
    Rect r = transformRect(rect);
    SDL_FRect sdlRect = r.toSDL();
    SDL_RenderRect(m_renderer, &sdlRect);
}

void Renderer::fillRect(float x, float y, float w, float h) {
    fillRect(Rect{x, y, w, h});
}

void Renderer::fillRect(const Rect& rect) {
    if (!m_renderer) return;
    Rect r = transformRect(rect);
    SDL_FRect sdlRect = r.toSDL();
    SDL_RenderFillRect(m_renderer, &sdlRect);
}

void Renderer::drawRoundedRect(const Rect& rect, float radius, int segments) {
    if (!m_renderer) return;
    if (radius <= 0.0f) {
        drawRect(rect);
        return;
    }

    Rect r = transformRect(rect);
    float scale = m_useCamera ? m_camera.zoom : 1.0f;
    float effRadius = radius * scale;
    float maxR = std::min(r.w, r.h) * 0.5f;
    effRadius = std::min(effRadius, maxR);
    if (segments < 4) segments = 4;

    std::vector<Vec2> points;
    points.reserve(segments * 4 + 1);

    // Corner centers
    Vec2 tlCenter{r.x + effRadius, r.y + effRadius};
    Vec2 trCenter{r.x + r.w - effRadius, r.y + effRadius};
    Vec2 brCenter{r.x + r.w - effRadius, r.y + r.h - effRadius};
    Vec2 blCenter{r.x + effRadius, r.y + r.h - effRadius};

    // Top Right corner (angles -90 to 0)
    for (int i = 0; i <= segments; ++i) {
        float angle = -PI * 0.5f + (PI * 0.5f * i / segments);
        points.push_back(trCenter + Vec2{std::cos(angle) * effRadius, std::sin(angle) * effRadius});
    }
    // Bottom Right corner (angles 0 to 90)
    for (int i = 0; i <= segments; ++i) {
        float angle = 0.0f + (PI * 0.5f * i / segments);
        points.push_back(brCenter + Vec2{std::cos(angle) * effRadius, std::sin(angle) * effRadius});
    }
    // Bottom Left corner (angles 90 to 180)
    for (int i = 0; i <= segments; ++i) {
        float angle = PI * 0.5f + (PI * 0.5f * i / segments);
        points.push_back(blCenter + Vec2{std::cos(angle) * effRadius, std::sin(angle) * effRadius});
    }
    // Top Left corner (angles 180 to 270)
    for (int i = 0; i <= segments; ++i) {
        float angle = PI + (PI * 0.5f * i / segments);
        points.push_back(tlCenter + Vec2{std::cos(angle) * effRadius, std::sin(angle) * effRadius});
    }

    // Connect last to first
    points.push_back(points.front());

    std::vector<SDL_FPoint> sdlPts(points.size());
    for (size_t i = 0; i < points.size(); ++i) {
        sdlPts[i] = points[i].toSDL();
    }
    SDL_RenderLines(m_renderer, sdlPts.data(), static_cast<int>(sdlPts.size()));
}

void Renderer::fillRoundedRect(const Rect& rect, float radius, int segments) {
    if (!m_renderer) return;
    if (radius <= 0.0f) {
        fillRect(rect);
        return;
    }

    Rect r = transformRect(rect);
    float scale = m_useCamera ? m_camera.zoom : 1.0f;
    float effRadius = radius * scale;
    float maxR = std::min(r.w, r.h) * 0.5f;
    effRadius = std::min(effRadius, maxR);
    if (segments < 4) segments = 4;

    // Internal rectangle pieces
    SDL_FRect centerRect{r.x + effRadius, r.y, r.w - effRadius * 2.0f, r.h};
    SDL_FRect leftRect{r.x, r.y + effRadius, effRadius, r.h - effRadius * 2.0f};
    SDL_FRect rightRect{r.x + r.w - effRadius, r.y + effRadius, effRadius, r.h - effRadius * 2.0f};

    SDL_RenderFillRect(m_renderer, &centerRect);
    SDL_RenderFillRect(m_renderer, &leftRect);
    SDL_RenderFillRect(m_renderer, &rightRect);

    // Four corner fans
    SDL_FColor color = m_currentColor.toSDLFloat();
    auto drawCornerFan = [&](const Vec2& center, float startAngle) {
        std::vector<SDL_Vertex> vertices(segments + 2);
        std::vector<int> indices(segments * 3);

        vertices[0] = SDL_Vertex{center.toSDL(), color, {0.0f, 0.0f}};
        for (int i = 0; i <= segments; ++i) {
            float angle = startAngle + (PI * 0.5f * i / segments);
            Vec2 p = center + Vec2{std::cos(angle) * effRadius, std::sin(angle) * effRadius};
            vertices[i + 1] = SDL_Vertex{p.toSDL(), color, {0.0f, 0.0f}};
        }

        for (int i = 0; i < segments; ++i) {
            indices[i * 3 + 0] = 0;
            indices[i * 3 + 1] = i + 1;
            indices[i * 3 + 2] = i + 2;
        }

        SDL_RenderGeometry(m_renderer, nullptr, vertices.data(), static_cast<int>(vertices.size()),
                           indices.data(), static_cast<int>(indices.size()));
    };

    drawCornerFan(Vec2{r.x + r.w - effRadius, r.y + effRadius}, -PI * 0.5f);        // Top Right
    drawCornerFan(Vec2{r.x + r.w - effRadius, r.y + r.h - effRadius}, 0.0f);         // Bottom Right
    drawCornerFan(Vec2{r.x + effRadius, r.y + r.h - effRadius}, PI * 0.5f);          // Bottom Left
    drawCornerFan(Vec2{r.x + effRadius, r.y + effRadius}, PI);                       // Top Left
}

void Renderer::drawCircle(float centerX, float centerY, float radius, int segments) {
    drawCircle(Vec2{centerX, centerY}, radius, segments);
}

void Renderer::drawCircle(const Vec2& center, float radius, int segments) {
    if (!m_renderer || radius <= 0.0f) return;
    if (segments < 8) segments = 8;

    Vec2 c = transformPoint(center);
    float effectiveR = m_useCamera ? (radius * m_camera.zoom) : radius;

    std::vector<SDL_FPoint> points(segments + 1);
    for (int i = 0; i <= segments; ++i) {
        float angle = 2.0f * PI * static_cast<float>(i) / static_cast<float>(segments);
        points[i] = SDL_FPoint{c.x + std::cos(angle) * effectiveR, c.y + std::sin(angle) * effectiveR};
    }

    SDL_RenderLines(m_renderer, points.data(), static_cast<int>(points.size()));
}

void Renderer::fillCircle(float centerX, float centerY, float radius, int segments) {
    fillCircle(Vec2{centerX, centerY}, radius, segments);
}

void Renderer::fillCircle(const Vec2& center, float radius, int segments) {
    if (!m_renderer || radius <= 0.0f) return;
    if (segments < 8) segments = 8;

    Vec2 c = transformPoint(center);
    float effectiveR = m_useCamera ? (radius * m_camera.zoom) : radius;
    SDL_FColor color = m_currentColor.toSDLFloat();

    std::vector<SDL_Vertex> vertices(segments + 2);
    std::vector<int> indices(segments * 3);

    vertices[0] = SDL_Vertex{c.toSDL(), color, {0.5f, 0.5f}};

    for (int i = 0; i <= segments; ++i) {
        float angle = 2.0f * PI * static_cast<float>(i) / static_cast<float>(segments);
        Vec2 p{c.x + std::cos(angle) * effectiveR, c.y + std::sin(angle) * effectiveR};
        vertices[i + 1] = SDL_Vertex{p.toSDL(), color, {0.5f + 0.5f * std::cos(angle), 0.5f + 0.5f * std::sin(angle)}};
    }

    for (int i = 0; i < segments; ++i) {
        indices[i * 3 + 0] = 0;
        indices[i * 3 + 1] = i + 1;
        indices[i * 3 + 2] = i + 2;
    }

    SDL_RenderGeometry(m_renderer, nullptr, vertices.data(), static_cast<int>(vertices.size()),
                       indices.data(), static_cast<int>(indices.size()));
}

void Renderer::drawRing(const Vec2& center, float innerRadius, float outerRadius, int segments) {
    if (!m_renderer || innerRadius >= outerRadius || outerRadius <= 0.0f) return;
    if (segments < 8) segments = 8;

    Vec2 c = transformPoint(center);
    float scale = m_useCamera ? m_camera.zoom : 1.0f;
    float inR = innerRadius * scale;
    float outR = outerRadius * scale;
    SDL_FColor color = m_currentColor.toSDLFloat();

    int numVertices = (segments + 1) * 2;
    int numIndices = segments * 6;

    std::vector<SDL_Vertex> vertices(numVertices);
    std::vector<int> indices(numIndices);

    for (int i = 0; i <= segments; ++i) {
        float angle = 2.0f * PI * static_cast<float>(i) / static_cast<float>(segments);
        float cosA = std::cos(angle);
        float sinA = std::sin(angle);

        Vec2 innerP{c.x + cosA * inR, c.y + sinA * inR};
        Vec2 outerP{c.x + cosA * outR, c.y + sinA * outR};

        vertices[i * 2 + 0] = SDL_Vertex{innerP.toSDL(), color, {0.0f, 0.0f}};
        vertices[i * 2 + 1] = SDL_Vertex{outerP.toSDL(), color, {1.0f, 1.0f}};
    }

    for (int i = 0; i < segments; ++i) {
        int i0 = i * 2;
        int i1 = i * 2 + 1;
        int i2 = (i + 1) * 2;
        int i3 = (i + 1) * 2 + 1;

        indices[i * 6 + 0] = i0;
        indices[i * 6 + 1] = i1;
        indices[i * 6 + 2] = i2;

        indices[i * 6 + 3] = i2;
        indices[i * 6 + 4] = i1;
        indices[i * 6 + 5] = i3;
    }

    SDL_RenderGeometry(m_renderer, nullptr, vertices.data(), numVertices, indices.data(), numIndices);
}

void Renderer::drawEllipse(const Vec2& center, float rx, float ry, int segments) {
    if (!m_renderer || rx <= 0.0f || ry <= 0.0f) return;
    if (segments < 8) segments = 8;

    Vec2 c = transformPoint(center);
    float scale = m_useCamera ? m_camera.zoom : 1.0f;
    float effRx = rx * scale;
    float effRy = ry * scale;

    std::vector<SDL_FPoint> points(segments + 1);
    for (int i = 0; i <= segments; ++i) {
        float angle = 2.0f * PI * static_cast<float>(i) / static_cast<float>(segments);
        points[i] = SDL_FPoint{c.x + std::cos(angle) * effRx, c.y + std::sin(angle) * effRy};
    }

    SDL_RenderLines(m_renderer, points.data(), static_cast<int>(points.size()));
}

void Renderer::fillEllipse(const Vec2& center, float rx, float ry, int segments) {
    if (!m_renderer || rx <= 0.0f || ry <= 0.0f) return;
    if (segments < 8) segments = 8;

    Vec2 c = transformPoint(center);
    float scale = m_useCamera ? m_camera.zoom : 1.0f;
    float effRx = rx * scale;
    float effRy = ry * scale;
    SDL_FColor color = m_currentColor.toSDLFloat();

    std::vector<SDL_Vertex> vertices(segments + 2);
    std::vector<int> indices(segments * 3);

    vertices[0] = SDL_Vertex{c.toSDL(), color, {0.5f, 0.5f}};

    for (int i = 0; i <= segments; ++i) {
        float angle = 2.0f * PI * static_cast<float>(i) / static_cast<float>(segments);
        Vec2 p{c.x + std::cos(angle) * effRx, c.y + std::sin(angle) * effRy};
        vertices[i + 1] = SDL_Vertex{p.toSDL(), color, {0.5f + 0.5f * std::cos(angle), 0.5f + 0.5f * std::sin(angle)}};
    }

    for (int i = 0; i < segments; ++i) {
        indices[i * 3 + 0] = 0;
        indices[i * 3 + 1] = i + 1;
        indices[i * 3 + 2] = i + 2;
    }

    SDL_RenderGeometry(m_renderer, nullptr, vertices.data(), static_cast<int>(vertices.size()),
                       indices.data(), static_cast<int>(indices.size()));
}

void Renderer::drawTriangle(const Vec2& p1, const Vec2& p2, const Vec2& p3) {
    if (!m_renderer) return;
    Vec2 t1 = transformPoint(p1);
    Vec2 t2 = transformPoint(p2);
    Vec2 t3 = transformPoint(p3);

    SDL_FPoint points[4] = {t1.toSDL(), t2.toSDL(), t3.toSDL(), t1.toSDL()};
    SDL_RenderLines(m_renderer, points, 4);
}

void Renderer::fillTriangle(const Vec2& p1, const Vec2& p2, const Vec2& p3) {
    fillTriangle(p1, p2, p3, m_currentColor, m_currentColor, m_currentColor);
}

void Renderer::fillTriangle(const Vec2& p1, const Vec2& p2, const Vec2& p3,
                            const Color& c1, const Color& c2, const Color& c3) {
    if (!m_renderer) return;

    Vec2 t1 = transformPoint(p1);
    Vec2 t2 = transformPoint(p2);
    Vec2 t3 = transformPoint(p3);

    SDL_Vertex vertices[3] = {
        {t1.toSDL(), c1.toSDLFloat(), {0.0f, 0.0f}},
        {t2.toSDL(), c2.toSDLFloat(), {1.0f, 0.0f}},
        {t3.toSDL(), c3.toSDLFloat(), {0.5f, 1.0f}}
    };

    SDL_RenderGeometry(m_renderer, nullptr, vertices, 3, nullptr, 0);
}

void Renderer::drawPolygon(const Vec2* points, size_t count) {
    if (!m_renderer || !points || count < 3) return;

    std::vector<SDL_FPoint> sdlPoints(count + 1);
    for (size_t i = 0; i < count; ++i) {
        Vec2 p = transformPoint(points[i]);
        sdlPoints[i] = p.toSDL();
    }
    sdlPoints[count] = sdlPoints[0]; // Close loop

    SDL_RenderLines(m_renderer, sdlPoints.data(), static_cast<int>(sdlPoints.size()));
}

void Renderer::drawPolygon(const std::vector<Vec2>& points) {
    drawPolygon(points.data(), points.size());
}

void Renderer::fillPolygon(const Vec2* points, size_t count) {
    if (!m_renderer || !points || count < 3) return;

    SDL_FColor color = m_currentColor.toSDLFloat();
    std::vector<SDL_Vertex> vertices(count);
    for (size_t i = 0; i < count; ++i) {
        Vec2 p = transformPoint(points[i]);
        vertices[i] = SDL_Vertex{p.toSDL(), color, {0.0f, 0.0f}};
    }

    // Triangle fan triangulation (for convex polygons)
    int numTriangles = static_cast<int>(count) - 2;
    std::vector<int> indices(numTriangles * 3);
    for (int i = 0; i < numTriangles; ++i) {
        indices[i * 3 + 0] = 0;
        indices[i * 3 + 1] = i + 1;
        indices[i * 3 + 2] = i + 2;
    }

    SDL_RenderGeometry(m_renderer, nullptr, vertices.data(), static_cast<int>(count),
                       indices.data(), static_cast<int>(indices.size()));
}

void Renderer::fillPolygon(const std::vector<Vec2>& points) {
    fillPolygon(points.data(), points.size());
}

void Renderer::renderGeometry(const SDL_Vertex* vertices, int numVertices,
                              const int* indices, int numIndices,
                              SDL_Texture* texture) {
    if (!m_renderer || !vertices || numVertices <= 0) return;
    SDL_RenderGeometry(m_renderer, texture, vertices, numVertices, indices, numIndices);
}

// Texture Operations

Texture Renderer::createTexture(int width, int height, SDL_TextureAccess access) {
    return Texture::create(m_renderer, width, height, access);
}

Texture Renderer::createTextureFromRGBA(int width, int height, const uint32_t* pixels) {
    return Texture::createFromRGBA(m_renderer, width, height, pixels);
}

Texture Renderer::createCheckerboardTexture(int width, int height, int cellSize, const Color& c1, const Color& c2) {
    return Texture::createCheckerboard(m_renderer, width, height, cellSize, c1, c2);
}

Texture Renderer::createCircleTexture(int radius, const Color& fillColor, const Color& outlineColor, float outlineThickness) {
    return Texture::createCircle(m_renderer, radius, fillColor, outlineColor, outlineThickness);
}

Texture Renderer::createGradientTexture(int width, int height, const Color& topColor, const Color& bottomColor) {
    return Texture::createGradient(m_renderer, width, height, topColor, bottomColor);
}

void Renderer::drawTexture(const Texture& texture, float x, float y) {
    if (!m_renderer || !texture.isValid()) return;
    Rect dstRect{x, y, static_cast<float>(texture.getWidth()), static_cast<float>(texture.getHeight())};
    drawTexture(texture, dstRect);
}

void Renderer::drawTexture(const Texture& texture, const Rect& dstRect) {
    if (!m_renderer || !texture.isValid()) return;
    Rect r = transformRect(dstRect);
    SDL_FRect sdlDst = r.toSDL();
    SDL_RenderTexture(m_renderer, texture.getNative(), nullptr, &sdlDst);
}

void Renderer::drawTexture(const Texture& texture, const Rect& srcRect, const Rect& dstRect) {
    if (!m_renderer || !texture.isValid()) return;
    Rect r = transformRect(dstRect);
    SDL_FRect sdlSrc = srcRect.toSDL();
    SDL_FRect sdlDst = r.toSDL();
    SDL_RenderTexture(m_renderer, texture.getNative(), &sdlSrc, &sdlDst);
}

void Renderer::drawTextureRotated(const Texture& texture, const Rect& dstRect, double angleDegrees,
                                  const Vec2* center, SDL_FlipMode flip) {
    if (!m_renderer || !texture.isValid()) return;
    Rect r = transformRect(dstRect);
    SDL_FRect sdlDst = r.toSDL();

    SDL_FPoint sdlCenter;
    SDL_FPoint* pCenter = nullptr;
    if (center) {
        sdlCenter = center->toSDL();
        pCenter = &sdlCenter;
    }

    double totalAngle = angleDegrees + (m_useCamera ? m_camera.rotation : 0.0);
    SDL_RenderTextureRotated(m_renderer, texture.getNative(), nullptr, &sdlDst, totalAngle, pCenter, flip);
}

void Renderer::drawTextureRotated(const Texture& texture, const Rect& srcRect, const Rect& dstRect,
                                  double angleDegrees, const Vec2* center, SDL_FlipMode flip) {
    if (!m_renderer || !texture.isValid()) return;
    Rect r = transformRect(dstRect);
    SDL_FRect sdlSrc = srcRect.toSDL();
    SDL_FRect sdlDst = r.toSDL();

    SDL_FPoint sdlCenter;
    SDL_FPoint* pCenter = nullptr;
    if (center) {
        sdlCenter = center->toSDL();
        pCenter = &sdlCenter;
    }

    double totalAngle = angleDegrees + (m_useCamera ? m_camera.rotation : 0.0);
    SDL_RenderTextureRotated(m_renderer, texture.getNative(), &sdlSrc, &sdlDst, totalAngle, pCenter, flip);
}

// Sprite Rendering

void Renderer::drawSprite(const Sprite& sprite) {
    if (!m_renderer || !sprite.texture || !sprite.texture->isValid()) return;

    Rect srcRect = sprite.getEffectiveSourceRect();
    Rect dstRect = sprite.getDestRect();
    Vec2 pivotPoint = sprite.getPivotPoint();

    drawSprite(*sprite.texture, srcRect, dstRect, sprite.rotation, &pivotPoint, sprite.flip, sprite.tint);
}

void Renderer::drawSprite(const AnimatedSprite& animatedSprite) {
    drawSprite(animatedSprite.getCurrentSprite());
}

void Renderer::drawSprite(const Texture& texture, const Vec2& position, const Color& tint) {
    if (!m_renderer || !texture.isValid()) return;
    Rect srcRect{0.0f, 0.0f, static_cast<float>(texture.getWidth()), static_cast<float>(texture.getHeight())};
    Rect dstRect{position.x, position.y, srcRect.w, srcRect.h};
    drawSprite(texture, srcRect, dstRect, 0.0, nullptr, SDL_FLIP_NONE, tint);
}

void Renderer::drawSprite(const Texture& texture, const Rect& srcRect, const Rect& dstRect,
                          double angleDegrees, const Vec2* pivot,
                          SDL_FlipMode flip, const Color& tint) {
    if (!m_renderer || !texture.isValid()) return;

    SDL_Texture* nativeTex = texture.getNative();
    bool hasTint = (tint != Color::White());

    if (hasTint) {
        SDL_SetTextureColorMod(nativeTex, tint.r, tint.g, tint.b);
        SDL_SetTextureAlphaMod(nativeTex, tint.a);
    }

    Rect r = transformRect(dstRect);
    SDL_FRect sdlSrc = srcRect.toSDL();
    SDL_FRect sdlDst = r.toSDL();

    SDL_FPoint sdlCenter;
    SDL_FPoint* pCenter = nullptr;
    if (pivot) {
        float scaleX = m_useCamera ? m_camera.zoom : 1.0f;
        float scaleY = m_useCamera ? m_camera.zoom : 1.0f;
        sdlCenter = SDL_FPoint{pivot->x * scaleX, pivot->y * scaleY};
        pCenter = &sdlCenter;
    }

    double totalAngle = angleDegrees + (m_useCamera ? m_camera.rotation : 0.0);
    SDL_RenderTextureRotated(m_renderer, nativeTex, &sdlSrc, &sdlDst, totalAngle, pCenter, flip);

    if (hasTint) {
        SDL_SetTextureColorMod(nativeTex, 255, 255, 255);
        SDL_SetTextureAlphaMod(nativeTex, 255);
    }
}

void Renderer::drawSprite(const Texture& texture, const Vec2& position, const Vec2& size,
                          double angleDegrees, const Vec2& normalizedPivot,
                          SDL_FlipMode flip, const Color& tint) {
    if (!m_renderer || !texture.isValid()) return;

    Rect srcRect{0.0f, 0.0f, static_cast<float>(texture.getWidth()), static_cast<float>(texture.getHeight())};
    float w = (size.x > 0.0f) ? size.x : srcRect.w;
    float h = (size.y > 0.0f) ? size.y : srcRect.h;
    Rect dstRect{position.x - normalizedPivot.x * w, position.y - normalizedPivot.y * h, w, h};
    Vec2 pivotPoint{normalizedPivot.x * w, normalizedPivot.y * h};

    drawSprite(texture, srcRect, dstRect, angleDegrees, &pivotPoint, flip, tint);
}

void Renderer::drawDebugText(const std::string& text, float x, float y, float scale) {
    if (!m_renderer || text.empty()) return;
    Vec2 p = transformPoint(Vec2{x, y});
    if (scale != 1.0f && scale > 0.0f) {
        Vec2 origScale = getScale();
        SDL_SetRenderScale(m_renderer, origScale.x * scale, origScale.y * scale);
        SDL_RenderDebugText(m_renderer, p.x / scale, p.y / scale, text.c_str());
        SDL_SetRenderScale(m_renderer, origScale.x, origScale.y);
    } else {
        SDL_RenderDebugText(m_renderer, p.x, p.y, text.c_str());
    }
}

void Renderer::drawDebugText(const std::string& text, const Vec2& pos, float scale) {
    drawDebugText(text, pos.x, pos.y, scale);
}

int Renderer::getWindowWidth() const {
    int w = 0, h = 0;
    if (m_window) {
        SDL_GetWindowSize(m_window, &w, &h);
    }
    return w;
}

int Renderer::getWindowHeight() const {
    int w = 0, h = 0;
    if (m_window) {
        SDL_GetWindowSize(m_window, &w, &h);
    }
    return h;
}

Vec2 Renderer::getWindowSize() const {
    return Vec2{static_cast<float>(getWindowWidth()), static_cast<float>(getWindowHeight())};
}

Vec2 Renderer::getRenderOutputSize() const {
    int w = 0, h = 0;
    if (m_renderer) {
        SDL_GetRenderOutputSize(m_renderer, &w, &h);
    }
    return Vec2{static_cast<float>(w), static_cast<float>(h)};
}

Vec2 Renderer::getLogicalSize() const {
    int w = 0, h = 0;
    SDL_RendererLogicalPresentation mode;
    if (m_renderer && SDL_GetRenderLogicalPresentation(m_renderer, &w, &h, &mode) && w > 0 && h > 0) {
        return Vec2{static_cast<float>(w), static_cast<float>(h)};
    }
    return getWindowSize();
}

Vec2 Renderer::getViewportSize() const {
    SDL_Rect rect;
    if (m_renderer && SDL_GetRenderViewport(m_renderer, &rect) && rect.w > 0 && rect.h > 0) {
        return Vec2{static_cast<float>(rect.w), static_cast<float>(rect.h)};
    }
    return getLogicalSize();
}

int Renderer::getViewportWidth() const {
    return static_cast<int>(getViewportSize().x);
}

int Renderer::getViewportHeight() const {
    return static_cast<int>(getViewportSize().y);
}

bool Renderer::convertEvent(SDL_Event& event) {
    if (!m_renderer) return false;
    return SDL_ConvertEventToRenderCoordinates(m_renderer, &event);
}

void Renderer::setWindowTitle(const std::string& title) {
    if (m_window) {
        SDL_SetWindowTitle(m_window, title.c_str());
    }
}

void Renderer::setVSync(bool enabled) {
    if (m_renderer) {
        SDL_SetRenderVSync(m_renderer, enabled ? 1 : SDL_RENDERER_VSYNC_DISABLED);
    }
}

bool Renderer::getVSync() const {
    int vsync = 0;
    if (m_renderer) {
        SDL_GetRenderVSync(m_renderer, &vsync);
    }
    return vsync != 0;
}

void Renderer::drawWorld(const World& world, bool renderDebugCollisionField) {
    // 1. Render RenderObjects (Trails, Glows, Rings, Shockwaves, Shapes, Annotations)
    for (const auto& obj : world.getRenderObjects()) {
        Vec2 center = obj.position;
        const Body* targetBody = nullptr;
        const KinematicBody* targetKb = nullptr;

        if (obj.targetBodyId > 0) {
            targetBody = world.findBody(obj.targetBodyId);
            if (!targetBody) continue; // Target body no longer exists
            center = targetBody->getPosition();
            if (targetBody->type == BodyType::Kinematic) {
                targetKb = static_cast<const KinematicBody*>(targetBody);
            }
        }

        Color drawCol = obj.color;
        if (obj.fadeAlpha && obj.maxLifetime > 0.0f) {
            float alphaRatio = std::clamp(obj.lifetime / obj.maxLifetime, 0.0f, 1.0f);
            drawCol = drawCol.withAlpha(static_cast<uint8_t>(drawCol.a * alphaRatio));
        }
        setDrawColor(drawCol);

        switch (obj.type) {
            case RenderObjectType::Line:
                drawLine(obj.p1, obj.p2);
                break;
            case RenderObjectType::Arrow: {
                drawLine(obj.p1, obj.p2);
                Vec2 dir = (obj.p2 - obj.p1).normalized();
                Vec2 perp = Vec2{-dir.y, dir.x};
                drawLine(obj.p2, obj.p2 - dir * 10.0f + perp * 5.0f);
                drawLine(obj.p2, obj.p2 - dir * 10.0f - perp * 5.0f);
                break;
            }
            case RenderObjectType::Rect: {
                float rx = (obj.targetBodyId > 0) ? (center.x - obj.size.x * 0.5f) : center.x;
                float ry = (obj.targetBodyId > 0) ? (center.y - obj.size.y * 0.5f) : center.y;
                drawRect(Rect{rx, ry, obj.size.x, obj.size.y});
                break;
            }
            case RenderObjectType::FilledRect: {
                float rx = (obj.targetBodyId > 0) ? (center.x - obj.size.x * 0.5f) : center.x;
                float ry = (obj.targetBodyId > 0) ? (center.y - obj.size.y * 0.5f) : center.y;
                fillRect(Rect{rx, ry, obj.size.x, obj.size.y});
                break;
            }
            case RenderObjectType::RoundedRect: {
                float rx = (obj.targetBodyId > 0) ? (center.x - obj.size.x * 0.5f) : center.x;
                float ry = (obj.targetBodyId > 0) ? (center.y - obj.size.y * 0.5f) : center.y;
                drawRoundedRect(Rect{rx, ry, obj.size.x, obj.size.y}, obj.cornerRadius);
                break;
            }
            case RenderObjectType::FilledRoundedRect: {
                float rx = (obj.targetBodyId > 0) ? (center.x - obj.size.x * 0.5f) : center.x;
                float ry = (obj.targetBodyId > 0) ? (center.y - obj.size.y * 0.5f) : center.y;
                fillRoundedRect(Rect{rx, ry, obj.size.x, obj.size.y}, obj.cornerRadius);
                break;
            }
            case RenderObjectType::Circle:
                drawCircle(center, obj.radius, 64);
                break;
            case RenderObjectType::FilledCircle:
                fillCircle(center, obj.radius, 64);
                break;
            case RenderObjectType::Ring:
                drawRing(center, obj.innerRadius, obj.outerRadius, 48);
                break;
            case RenderObjectType::Glow: {
                float pulse = (obj.pulseSpeed > 0.0f) ? (0.5f + 0.5f * std::sin(SDL_GetTicksNS() * 1e-9f * obj.pulseSpeed)) : 0.0f;
                drawRing(center, obj.innerRadius, obj.outerRadius + 3.0f * pulse, 48);
                break;
            }
            case RenderObjectType::Trail: {
                if (targetKb && !targetKb->trailHistory.empty()) {
                    size_t count = targetKb->trailHistory.size();
                    for (size_t k = 1; k < count; ++k) {
                        const auto& p0 = targetKb->trailHistory[k - 1];
                        const auto& p1 = targetKb->trailHistory[k];

                        float lifeRatio = std::clamp(p1.currentLifetime / p1.maxLifetime, 0.0f, 1.0f);
                        if (lifeRatio <= 0.001f) continue;

                        float fadeAlpha = std::pow(lifeRatio, 1.30f);
                        uint8_t a = static_cast<uint8_t>(fadeAlpha * static_cast<float>(obj.color.a));
                        if (a == 0) continue;

                        setDrawColor(obj.color.withAlpha(a));
                        drawLine(p0.position, p1.position);
                    }

                    const auto& lastPt = targetKb->trailHistory.back();
                    uint8_t tipAlpha = static_cast<uint8_t>(std::min(255, static_cast<int>(obj.color.a * 1.1f)));
                    setDrawColor(obj.color.withAlpha(tipAlpha));
                    drawLine(lastPt.position, targetKb->getPosition());
                }
                break;
            }
            case RenderObjectType::Triangle:
                drawTriangle(obj.p1, obj.p2, obj.p3);
                break;
            case RenderObjectType::FilledTriangle:
                fillTriangle(obj.p1, obj.p2, obj.p3, obj.color, obj.secondaryColor, obj.tertiaryColor);
                break;
            case RenderObjectType::Polygon:
                if (!obj.points.empty()) drawPolygon(obj.points);
                break;
            case RenderObjectType::FilledPolygon:
                if (!obj.points.empty()) fillPolygon(obj.points);
                break;
            case RenderObjectType::Text:
                drawDebugText(obj.text, center, obj.textScale);
                break;
        }
    }

    // 2. Render Debug Collision Field (if active)
    if (renderDebugCollisionField) {
        setDrawColor(Color(0, 255, 180, 40));
        for (const auto& [key, bodies] : world.getCollisionField().getField()) {
            if (!bodies.empty()) {
                int32_t cx = 0, cy = 0;
                CollisionBodyField::decodeCoord(key, cx, cy);
                drawPoint(static_cast<float>(cx), static_cast<float>(cy));
            }
        }
    }

    // 3. Render Static Bodies
    for (const auto& sb : world.getStaticBodies()) {
        setDrawColor(sb->color);
        switch (sb->shapeType) {
            case BodyShapeType::Rectangle:
                if (std::abs(sb->rotation) > 0.001f) {
                    float rad = sb->rotation * (3.14159265f / 180.0f);
                    Vec2 pos = sb->getPosition();
                    Vec2 p1 = pos + Vec2{-sb->x_rad, -sb->y_rad}.rotated(rad);
                    Vec2 p2 = pos + Vec2{ sb->x_rad, -sb->y_rad}.rotated(rad);
                    Vec2 p3 = pos + Vec2{ sb->x_rad,  sb->y_rad}.rotated(rad);
                    Vec2 p4 = pos + Vec2{-sb->x_rad,  sb->y_rad}.rotated(rad);
                    std::vector<Vec2> verts = {p1, p2, p3, p4};
                    fillPolygon(verts);
                    if (sb->outlineColor.a > 0) {
                        setDrawColor(sb->outlineColor);
                        drawPolygon(verts);
                    }
                } else {
                    fillRect(Rect{sb->x_pos - sb->x_rad, sb->y_pos - sb->y_rad, sb->x_rad * 2.0f, sb->y_rad * 2.0f});
                    if (sb->outlineColor.a > 0) {
                        setDrawColor(sb->outlineColor);
                        drawRect(Rect{sb->x_pos - sb->x_rad, sb->y_pos - sb->y_rad, sb->x_rad * 2.0f, sb->y_rad * 2.0f});
                    }
                }
                break;
            case BodyShapeType::RoundedRectangle:
                fillRoundedRect(Rect{sb->x_pos - sb->x_rad, sb->y_pos - sb->y_rad, sb->x_rad * 2.0f, sb->y_rad * 2.0f},
                                std::min(sb->x_rad, sb->y_rad) * 0.4f);
                if (sb->outlineColor.a > 0) {
                    setDrawColor(sb->outlineColor);
                    drawRoundedRect(Rect{sb->x_pos - sb->x_rad, sb->y_pos - sb->y_rad, sb->x_rad * 2.0f, sb->y_rad * 2.0f},
                                    std::min(sb->x_rad, sb->y_rad) * 0.4f);
                }
                break;
            case BodyShapeType::Capsule: {
                float capR = std::min(sb->x_rad, sb->y_rad);
                fillRoundedRect(Rect{sb->x_pos - sb->x_rad, sb->y_pos - sb->y_rad, sb->x_rad * 2.0f, sb->y_rad * 2.0f}, capR);
                if (sb->outlineColor.a > 0) {
                    setDrawColor(sb->outlineColor);
                    drawRoundedRect(Rect{sb->x_pos - sb->x_rad, sb->y_pos - sb->y_rad, sb->x_rad * 2.0f, sb->y_rad * 2.0f}, capR);
                }
                break;
            }
            case BodyShapeType::Circle:
            default:
                fillCircle(sb->getPosition(), sb->x_rad);
                if (sb->outlineColor.a > 0) {
                    setDrawColor(sb->outlineColor);
                    drawCircle(sb->getPosition(), sb->x_rad);
                }
                break;
        }
    }

    // 3.5. Render Distance Joints (Rods and Pin Bearings)
    for (const auto& joint : world.getDistanceJoints()) {
        if (!joint.visible) continue;
        Vec2 pA = world.getJointAnchorAWorld(joint);
        Vec2 pB = world.getJointAnchorBWorld(joint);

        // Draw connecting rod
        setDrawColor(joint.color);
        drawThickLine(pA, pB, joint.thickness);

        // Draw pivot pin bearings
        Color pinColor = joint.color;
        pinColor.r = static_cast<uint8_t>(std::min(255, pinColor.r + 40));
        pinColor.g = static_cast<uint8_t>(std::min(255, pinColor.g + 40));
        pinColor.b = static_cast<uint8_t>(std::min(255, pinColor.b + 40));
        setDrawColor(pinColor);
        fillCircle(pA, joint.thickness * 0.8f + 1.5f);
        fillCircle(pB, joint.thickness * 0.8f + 1.5f);

        // Draw pin core
        setDrawColor(Color(25, 30, 40, 220));
        fillCircle(pA, joint.thickness * 0.4f + 0.5f);
        fillCircle(pB, joint.thickness * 0.4f + 0.5f);
    }

    // 4. Render Kinematic Bodies
    for (const auto& kb : world.getKinematicBodies()) {
        if (kb->gravity > 0.0f) {
            setDrawColor(Color(120, 200, 255, 60));
            drawRing(kb->getPosition(), kb->x_rad + 6.0f, kb->x_rad + 10.0f, 36);
            setDrawColor(Color(120, 200, 255, 25));
            drawRing(kb->getPosition(), kb->x_rad + 14.0f, kb->x_rad + 16.0f, 36);
        }

        Color bodyCol = kb->color;
        if (!kb->colliding) {
            bodyCol.a = static_cast<uint8_t>(std::min(static_cast<int>(bodyCol.a), 140));
        }

        setDrawColor(bodyCol);

        switch (kb->shapeType) {
            case BodyShapeType::Rectangle:
                if (std::abs(kb->rotation) > 0.001f) {
                    float rad = kb->rotation * (3.14159265f / 180.0f);
                    Vec2 pos = kb->getPosition();
                    Vec2 p1 = pos + Vec2{-kb->x_rad, -kb->y_rad}.rotated(rad);
                    Vec2 p2 = pos + Vec2{ kb->x_rad, -kb->y_rad}.rotated(rad);
                    Vec2 p3 = pos + Vec2{ kb->x_rad,  kb->y_rad}.rotated(rad);
                    Vec2 p4 = pos + Vec2{-kb->x_rad,  kb->y_rad}.rotated(rad);
                    std::vector<Vec2> verts = {p1, p2, p3, p4};
                    fillPolygon(verts);
                    if (kb->outlineColor.a > 0) {
                        setDrawColor(kb->outlineColor);
                        drawPolygon(verts);
                    }
                } else {
                    fillRect(Rect{kb->x_pos - kb->x_rad, kb->y_pos - kb->y_rad, kb->x_rad * 2.0f, kb->y_rad * 2.0f});
                    if (kb->outlineColor.a > 0) {
                        setDrawColor(kb->outlineColor);
                        drawRect(Rect{kb->x_pos - kb->x_rad, kb->y_pos - kb->y_rad, kb->x_rad * 2.0f, kb->y_rad * 2.0f});
                    }
                }
                break;
            case BodyShapeType::RoundedRectangle:
                fillRoundedRect(Rect{kb->x_pos - kb->x_rad, kb->y_pos - kb->y_rad, kb->x_rad * 2.0f, kb->y_rad * 2.0f},
                                std::min(kb->x_rad, kb->y_rad) * 0.35f);
                if (kb->outlineColor.a > 0) {
                    setDrawColor(kb->outlineColor);
                    drawRoundedRect(Rect{kb->x_pos - kb->x_rad, kb->y_pos - kb->y_rad, kb->x_rad * 2.0f, kb->y_rad * 2.0f},
                                    std::min(kb->x_rad, kb->y_rad) * 0.35f);
                }
                break;
            case BodyShapeType::Capsule: {
                float capR = std::min(kb->x_rad, kb->y_rad);
                fillRoundedRect(Rect{kb->x_pos - kb->x_rad, kb->y_pos - kb->y_rad, kb->x_rad * 2.0f, kb->y_rad * 2.0f}, capR);
                if (kb->outlineColor.a > 0) {
                    setDrawColor(kb->outlineColor);
                    drawRoundedRect(Rect{kb->x_pos - kb->x_rad, kb->y_pos - kb->y_rad, kb->x_rad * 2.0f, kb->y_rad * 2.0f}, capR);
                }
                break;
            }
            case BodyShapeType::Triangle: {
                float rad = kb->rotation * (3.14159265f / 180.0f);
                Vec2 p1 = kb->getPosition() + Vec2{0.0f, -kb->y_rad}.rotated(rad);
                Vec2 p2 = kb->getPosition() + Vec2{-kb->x_rad * 0.866f, kb->y_rad * 0.5f}.rotated(rad);
                Vec2 p3 = kb->getPosition() + Vec2{kb->x_rad * 0.866f, kb->y_rad * 0.5f}.rotated(rad);
                fillTriangle(p1, p2, p3);
                if (kb->outlineColor.a > 0) {
                    setDrawColor(kb->outlineColor);
                    drawTriangle(p1, p2, p3);
                }
                break;
            }
            case BodyShapeType::Star: {
                std::vector<Vec2> starVerts;
                int points = 5;
                starVerts.reserve(points * 2);
                float step = 3.14159265358979323846f / static_cast<float>(points);
                float rotRad = kb->rotation * (3.14159265358979323846f / 180.0f);
                for (int i = 0; i < points * 2; ++i) {
                    float r = (i % 2 == 0) ? kb->x_rad : kb->x_rad * 0.45f;
                    float angle = i * step - 3.14159265358979323846f * 0.5f + rotRad;
                    starVerts.push_back(kb->getPosition() + Vec2{std::cos(angle) * r, std::sin(angle) * r});
                }
                fillPolygon(starVerts);
                if (kb->outlineColor.a > 0) {
                    setDrawColor(kb->outlineColor);
                    drawPolygon(starVerts);
                }
                break;
            }
            case BodyShapeType::Circle:
            default:
                fillCircle(kb->getPosition(), kb->x_rad);
                if (kb->outlineColor.a > 0) {
                    setDrawColor(kb->outlineColor);
                    drawCircle(kb->getPosition(), kb->x_rad);
                }
                break;
        }

        if (kb->rotSpeed != 0.0f) {
            float rad = kb->rotation * (3.14159265f / 180.0f);
            Vec2 tip = kb->getPosition() + Vec2{std::cos(rad), std::sin(rad)} * (kb->x_rad * 0.7f);
            setDrawColor(Color::White().withAlpha(180));
            drawLine(kb->getPosition(), tip);
        }
    }
}

} // namespace Boxer
