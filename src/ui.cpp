#include "ui.hpp"
#include <cstdio>
#include <cmath>
#include <algorithm>

namespace Boxer {

int UIContext::makeId(const char* str, int index) {
    uint32_t hash = 2166136261u;
    while (*str) {
        hash ^= static_cast<uint8_t>(*str++);
        hash *= 16777619u;
    }
    hash ^= static_cast<uint32_t>(index);
    hash *= 16777619u;
    return static_cast<int>(hash & 0x7FFFFFFF);
}

void UIContext::beginFrame(const Vec2& mouseScreen, bool mouseLeftDown, bool mouseLeftPressed,
                           bool mouseLeftReleased, const std::string& typedText,
                           SDL_Keycode keyPressed, float dt) {
    m_mouse = mouseScreen;
    m_leftDown = mouseLeftDown;
    m_leftPressed = mouseLeftPressed;
    m_leftReleased = mouseLeftReleased;
    m_typedText = typedText;
    m_keyPressed = keyPressed;
    m_dt = dt;

    m_cursorBlink += dt;
    if (m_cursorBlink > 1.0f) m_cursorBlink -= 1.0f;

    m_hoveredId = 0;

    if (m_leftReleased) {
        m_activeId = 0;
        m_isDraggingFloat = false;
    }
}

void UIContext::endFrame() {
    // If left clicked on empty space (outside any widget), clear text input focus
    if (m_leftPressed && m_hoveredId == 0) {
        m_focusedTextInputId = 0;
    }
}

bool UIContext::button(Renderer& renderer, int id, const Rect& rect, const std::string& label, bool active) {
    bool hovered = rect.contains(m_mouse.x, m_mouse.y);
    if (hovered) m_hoveredId = id;

    Color bg = active ? m_style.bgActive : (hovered ? m_style.bgHover : m_style.bgLight);
    Color border = hovered ? m_style.accent : m_style.border;

    renderer.setDrawColor(bg);
    renderer.fillRoundedRect(rect, 4.0f);
    renderer.setDrawColor(border);
    renderer.drawRoundedRect(rect, 4.0f);

    float textX = rect.x + 8.0f;
    float textY = rect.y + (rect.h - 8.0f) * 0.5f;
    renderer.setDrawColor(active ? Color::White() : (hovered ? m_style.accent : m_style.text));
    renderer.drawDebugText(label, textX, textY, 1.0f);

    return hovered && m_leftPressed;
}

bool UIContext::textInput(Renderer& renderer, int id, const Rect& rect, std::string& text,
                          const std::string& placeholder, bool numericOnly) {
    bool hovered = rect.contains(m_mouse.x, m_mouse.y);
    if (hovered) m_hoveredId = id;

    if (hovered && m_leftPressed) {
        m_focusedTextInputId = id;
    }

    bool isFocused = (m_focusedTextInputId == id);

    // Handle typing and keyboard input if focused
    if (isFocused) {
        // Typed characters
        for (char c : m_typedText) {
            if (numericOnly) {
                if ((c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+') {
                    text.push_back(c);
                }
            } else if (c >= 32 && c <= 126) {
                text.push_back(c);
            }
        }

        // Backspace
        if (m_keyPressed == SDLK_BACKSPACE && !text.empty()) {
            text.pop_back();
        }

        // Enter or Escape commits / finishes
        if (m_keyPressed == SDLK_RETURN || m_keyPressed == SDLK_KP_ENTER || m_keyPressed == SDLK_ESCAPE) {
            m_focusedTextInputId = 0;
            return true;
        }

        // Clipboard paste (Ctrl+V)
        SDL_Keymod mod = SDL_GetModState();
        if ((mod & SDL_KMOD_CTRL) || (mod & SDL_KMOD_GUI)) {
            if (m_keyPressed == SDLK_V && SDL_HasClipboardText()) {
                char* clip = SDL_GetClipboardText();
                if (clip) {
                    std::string clipStr(clip);
                    for (char c : clipStr) {
                        if (numericOnly) {
                            if ((c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+') text.push_back(c);
                        } else if (c >= 32 && c <= 126) {
                            text.push_back(c);
                        }
                    }
                    SDL_free(clip);
                }
            }
        }
    }

    // Render Box
    Color bg = isFocused ? Color(20, 26, 36) : (hovered ? m_style.bgHover : m_style.bgDark);
    Color border = isFocused ? m_style.accent : (hovered ? m_style.accentHover : m_style.border);

    renderer.setDrawColor(bg);
    renderer.fillRoundedRect(rect, 4.0f);
    renderer.setDrawColor(border);
    renderer.drawRoundedRect(rect, 4.0f);

    float textX = rect.x + 8.0f;
    float textY = rect.y + (rect.h - 8.0f) * 0.5f;

    if (text.empty() && !isFocused) {
        renderer.setDrawColor(m_style.textMuted);
        renderer.drawDebugText(placeholder, textX, textY, 1.0f);
    } else {
        renderer.setDrawColor(m_style.text);
        renderer.drawDebugText(text, textX, textY, 1.0f);

        // Blinking cursor
        if (isFocused && m_cursorBlink < 0.5f) {
            float cursorX = textX + static_cast<float>(text.length() * 8);
            renderer.setDrawColor(m_style.accent);
            renderer.drawLine(cursorX, rect.y + 4.0f, cursorX, rect.y + rect.h - 4.0f);
        }
    }

    return isFocused && (m_keyPressed == SDLK_RETURN || m_keyPressed == SDLK_KP_ENTER);
}

bool UIContext::dragFloat(Renderer& renderer, int id, const Rect& rect, const std::string& label,
                          float& value, float speed, float minVal, float maxVal, const char* format) {
    bool hovered = rect.contains(m_mouse.x, m_mouse.y);
    if (hovered) m_hoveredId = id;

    bool valueChanged = false;

    if (hovered && m_leftPressed) {
        m_activeId = id;
        m_dragStartMouseX = m_mouse.x;
        m_dragStartValue = value;
        m_isDraggingFloat = true;
    }

    if (m_activeId == id && m_isDraggingFloat && m_leftDown) {
        float delta = (m_mouse.x - m_dragStartMouseX) * speed;
        float newVal = std::clamp(m_dragStartValue + delta, minVal, maxVal);
        if (std::abs(newVal - value) > 1e-6f) {
            value = newVal;
            valueChanged = true;
        }
    }

    bool isActive = (m_activeId == id);
    Color bg = isActive ? m_style.bgActive : (hovered ? m_style.bgHover : m_style.bgLight);
    Color border = (isActive || hovered) ? m_style.accent : m_style.border;

    renderer.setDrawColor(bg);
    renderer.fillRoundedRect(rect, 4.0f);
    renderer.setDrawColor(border);
    renderer.drawRoundedRect(rect, 4.0f);

    // Render Label and Formatted Value
    char buf[64];
    std::snprintf(buf, sizeof(buf), format, value);
    std::string valStr(buf);

    float textY = rect.y + (rect.h - 8.0f) * 0.5f;

    if (!label.empty()) {
        renderer.setDrawColor(m_style.textMuted);
        renderer.drawDebugText(label, rect.x + 8.0f, textY, 1.0f);
    }

    renderer.setDrawColor(isActive ? Color::White() : m_style.text);
    float valX = rect.x + rect.w - static_cast<float>(valStr.length() * 8) - 10.0f;
    renderer.drawDebugText(valStr, valX, textY, 1.0f);

    return valueChanged;
}

bool UIContext::dragInt(Renderer& renderer, int id, const Rect& rect, const std::string& label,
                        int& value, int speed, int minVal, int maxVal) {
    float fVal = static_cast<float>(value);
    bool changed = dragFloat(renderer, id, rect, label, fVal, static_cast<float>(speed),
                             static_cast<float>(minVal), static_cast<float>(maxVal), "%.0f");
    if (changed) {
        value = static_cast<int>(std::round(fVal));
    }
    return changed;
}

bool UIContext::checkbox(Renderer& renderer, int id, const Rect& rect, const std::string& label, bool& value) {
    bool hovered = rect.contains(m_mouse.x, m_mouse.y);
    if (hovered) m_hoveredId = id;

    bool clicked = hovered && m_leftPressed;
    if (clicked) {
        value = !value;
    }

    float boxSize = 16.0f;
    Rect boxRect{rect.x, rect.y + (rect.h - boxSize) * 0.5f, boxSize, boxSize};

    Color bg = value ? m_style.accent : (hovered ? m_style.bgHover : m_style.bgDark);
    Color border = hovered ? m_style.accentHover : m_style.border;

    renderer.setDrawColor(bg);
    renderer.fillRoundedRect(boxRect, 3.0f);
    renderer.setDrawColor(border);
    renderer.drawRoundedRect(boxRect, 3.0f);

    if (value) {
        renderer.setDrawColor(Color::Black());
        renderer.drawDebugText("x", boxRect.x + 4.0f, boxRect.y + 4.0f, 1.0f);
    }

    if (!label.empty()) {
        renderer.setDrawColor(hovered ? Color::White() : m_style.text);
        renderer.drawDebugText(label, rect.x + boxSize + 8.0f, rect.y + (rect.h - 8.0f) * 0.5f, 1.0f);
    }

    return clicked;
}

bool UIContext::dropdown(Renderer& renderer, int id, const Rect& rect, const std::string& label,
                         const std::vector<std::string>& items, int& selectedIdx, bool& isOpen) {
    bool hovered = rect.contains(m_mouse.x, m_mouse.y);
    if (hovered) m_hoveredId = id;

    if (hovered && m_leftPressed) {
        isOpen = !isOpen;
    }

    Color bg = isOpen ? m_style.bgHover : (hovered ? m_style.bgLight : m_style.bgDark);
    Color border = isOpen ? m_style.accent : (hovered ? m_style.accentHover : m_style.border);

    renderer.setDrawColor(bg);
    renderer.fillRoundedRect(rect, 4.0f);
    renderer.setDrawColor(border);
    renderer.drawRoundedRect(rect, 4.0f);

    std::string currentText = (selectedIdx >= 0 && selectedIdx < static_cast<int>(items.size()))
                              ? items[selectedIdx] : (label.empty() ? "Select..." : label);

    float textY = rect.y + (rect.h - 8.0f) * 0.5f;
    renderer.setDrawColor(m_style.text);
    renderer.drawDebugText(currentText, rect.x + 8.0f, textY, 1.0f);

    // Down arrow indicator
    renderer.setDrawColor(m_style.textMuted);
    renderer.drawDebugText(isOpen ? "^" : "v", rect.x + rect.w - 16.0f, textY, 1.0f);

    bool selectionChanged = false;

    // Render open popup list
    if (isOpen) {
        float itemH = 24.0f;
        float popY = rect.y + rect.h + 2.0f;
        float popH = itemH * static_cast<float>(items.size());
        Rect popRect{rect.x, popY, rect.w, popH};

        renderer.setDrawColor(m_style.bgDark);
        renderer.fillRoundedRect(popRect, 4.0f);
        renderer.setDrawColor(m_style.border);
        renderer.drawRoundedRect(popRect, 4.0f);

        for (size_t i = 0; i < items.size(); ++i) {
            Rect iRect{rect.x, popY + static_cast<float>(i) * itemH, rect.w, itemH};
            bool iHover = iRect.contains(m_mouse.x, m_mouse.y);
            if (iHover) {
                m_hoveredId = id + 100 + static_cast<int>(i);
                renderer.setDrawColor(m_style.bgHover);
                renderer.fillRect(iRect);
            }

            renderer.setDrawColor((static_cast<int>(i) == selectedIdx) ? m_style.accent : m_style.text);
            renderer.drawDebugText(items[i], iRect.x + 8.0f, iRect.y + 8.0f, 1.0f);

            if (iHover && m_leftPressed) {
                selectedIdx = static_cast<int>(i);
                isOpen = false;
                selectionChanged = true;
            }
        }
    }

    return selectionChanged;
}

bool UIContext::colorSwatchGrid(Renderer& renderer, int baseId, const Rect& rect, Color& currentColor,
                                const std::vector<Color>& palette) {
    if (palette.empty()) return false;

    bool changed = false;
    int cols = 6;
    float swatchW = (rect.w - static_cast<float>(cols - 1) * 4.0f) / static_cast<float>(cols);
    float swatchH = 20.0f;

    for (size_t i = 0; i < palette.size(); ++i) {
        int r = static_cast<int>(i / cols);
        int c = static_cast<int>(i % cols);
        float sX = rect.x + static_cast<float>(c) * (swatchW + 4.0f);
        float sY = rect.y + static_cast<float>(r) * (swatchH + 4.0f);
        Rect sRect{sX, sY, swatchW, swatchH};

        bool hovered = sRect.contains(m_mouse.x, m_mouse.y);
        if (hovered) m_hoveredId = baseId + static_cast<int>(i);

        bool isSelected = (palette[i].toRGBA32() == currentColor.toRGBA32());

        renderer.setDrawColor(palette[i]);
        renderer.fillRoundedRect(sRect, 3.0f);

        if (isSelected || hovered) {
            renderer.setDrawColor(isSelected ? Color::White() : m_style.accent);
            renderer.drawRoundedRect(sRect, 3.0f);
        }

        if (hovered && m_leftPressed) {
            currentColor = palette[i];
            changed = true;
        }
    }

    return changed;
}

bool UIContext::tabButton(Renderer& renderer, int id, const Rect& rect, const std::string& title, bool active) {
    bool hovered = rect.contains(m_mouse.x, m_mouse.y);
    if (hovered) m_hoveredId = id;

    Color bg = active ? m_style.bgMedium : (hovered ? m_style.bgLight : m_style.bgDark);
    renderer.setDrawColor(bg);
    renderer.fillRoundedRect(rect, 4.0f);

    if (active) {
        // Top accent line indicator
        renderer.setDrawColor(m_style.accent);
        renderer.drawLine(rect.x + 4.0f, rect.y + 1.0f, rect.x + rect.w - 4.0f, rect.y + 1.0f);
    }

    renderer.setDrawColor(active ? Color::White() : (hovered ? m_style.text : m_style.textMuted));
    float textX = rect.x + 8.0f;
    float textY = rect.y + (rect.h - 8.0f) * 0.5f;
    renderer.drawDebugText(title, textX, textY, 1.0f);

    return hovered && m_leftPressed;
}

void UIContext::label(Renderer& renderer, const Rect& rect, const std::string& text,
                      const Color& color, float scale) {
    renderer.setDrawColor(color);
    renderer.drawDebugText(text, rect.x, rect.y + (rect.h - 8.0f * scale) * 0.5f, scale);
}

void UIContext::panel(Renderer& renderer, const Rect& rect, const std::string& title) {
    renderer.setDrawColor(m_style.bgDark);
    renderer.fillRoundedRect(rect, 6.0f);
    renderer.setDrawColor(m_style.border);
    renderer.drawRoundedRect(rect, 6.0f);

    if (!title.empty()) {
        Rect headerRect{rect.x, rect.y, rect.w, 28.0f};
        renderer.setDrawColor(m_style.bgMedium);
        renderer.fillRoundedRect(headerRect, 6.0f);
        renderer.setDrawColor(m_style.border);
        renderer.drawLine(rect.x, rect.y + 28.0f, rect.x + rect.w, rect.y + 28.0f);

        renderer.setDrawColor(m_style.accent);
        renderer.drawDebugText(title, rect.x + 12.0f, rect.y + 10.0f, 1.0f);
    }
}

void UIContext::separator(Renderer& renderer, float x, float y, float width) {
    renderer.setDrawColor(m_style.border);
    renderer.drawLine(x, y, x + width, y);
}

} // namespace Boxer
