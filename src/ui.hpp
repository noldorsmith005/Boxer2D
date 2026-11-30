#pragma once

#include "../modules/math/rect.hpp"
#include "../modules/math/color.hpp"
#include "../modules/renderer/renderer.hpp"
#include <SDL3/SDL.h>
#include <string>
#include <vector>

namespace Boxer {

struct UIStyle {
    Color bgDark = Color(16, 20, 28, 245);
    Color bgMedium = Color(26, 33, 46, 245);
    Color bgLight = Color(40, 50, 68);
    Color bgHover = Color(52, 66, 90);
    Color bgActive = Color(30, 110, 190);
    Color accent = Color(0, 200, 255);
    Color accentHover = Color(60, 220, 255);
    Color text = Color::White();
    Color textMuted = Color(150, 165, 185);
    Color border = Color(48, 60, 80);
    Color success = Color(40, 185, 95);
    Color danger = Color(215, 55, 55);
    Color warning = Color(245, 160, 30);
};

class UIContext {
public:
    UIContext() = default;

    /// Begin UI frame, feeding input events
    void beginFrame(const Vec2& mouseScreen, bool mouseLeftDown, bool mouseLeftPressed,
                    bool mouseLeftReleased, const std::string& typedText = "",
                    SDL_Keycode keyPressed = SDLK_UNKNOWN, float dt = 0.016f);
    void endFrame();

    // Widget ID helper
    static int makeId(const char* str, int index = 0);

    // Core Interactive Widgets
    bool button(Renderer& renderer, int id, const Rect& rect, const std::string& label, bool active = false);
    bool textInput(Renderer& renderer, int id, const Rect& rect, std::string& text, const std::string& placeholder = "", bool numericOnly = false);
    bool dragFloat(Renderer& renderer, int id, const Rect& rect, const std::string& label, float& value, float speed = 0.1f, float minVal = -1e6f, float maxVal = 1e6f, const char* format = "%.2f");
    bool dragInt(Renderer& renderer, int id, const Rect& rect, const std::string& label, int& value, int speed = 1, int minVal = -100000, int maxVal = 100000);
    bool checkbox(Renderer& renderer, int id, const Rect& rect, const std::string& label, bool& value);
    bool dropdown(Renderer& renderer, int id, const Rect& rect, const std::string& label, const std::vector<std::string>& items, int& selectedIdx, bool& isOpen);
    bool colorSwatchGrid(Renderer& renderer, int baseId, const Rect& rect, Color& currentColor, const std::vector<Color>& palette);
    bool tabButton(Renderer& renderer, int id, const Rect& rect, const std::string& title, bool active);

    // Containers & Labels
    void label(Renderer& renderer, const Rect& rect, const std::string& text, const Color& color = Color::White(), float scale = 1.0f);
    void panel(Renderer& renderer, const Rect& rect, const std::string& title = "");
    void separator(Renderer& renderer, float x, float y, float width);

    // Queries
    [[nodiscard]] bool isAnyWidgetHovered() const { return m_hoveredId != 0; }
    [[nodiscard]] bool isKeyboardCaptured() const { return m_focusedTextInputId != 0; }
    [[nodiscard]] const UIStyle& getStyle() const { return m_style; }
    void clearFocus() { m_focusedTextInputId = 0; }

private:
    UIStyle m_style;
    Vec2 m_mouse = {0.0f, 0.0f};
    bool m_leftDown = false;
    bool m_leftPressed = false;
    bool m_leftReleased = false;
    std::string m_typedText;
    SDL_Keycode m_keyPressed = SDLK_UNKNOWN;
    float m_dt = 0.016f;

    int m_hoveredId = 0;
    int m_activeId = 0;
    int m_focusedTextInputId = 0;
    float m_cursorBlink = 0.0f;

    // DragFloat interaction state
    float m_dragStartMouseX = 0.0f;
    float m_dragStartValue = 0.0f;
    bool m_isDraggingFloat = false;
};

} // namespace Boxer
