#pragma once

#include <cmath>
#include <cstddef>
#include <string>

#include <SFML/Graphics.hpp>

#include "InputComponent.h"

// Shared drawing + button code, same look as MenuSystem.
// Used by the pause scene, the finish scene and the "collect all acorns" banner.

namespace ECSEngine {
// "Pressed" = down now but not down last frame
inline bool JustPressed(const InputComponent& input, sf::Keyboard::Scancode key) {
    size_t i = static_cast<size_t>(key);
    return input.keydown.test(i) && !input.lastKeydown.test(i);
}

namespace Ui {

// Palette (same colors as the menu)
inline const sf::Color kCream{250, 235, 200};
inline const sf::Color kGold{255, 205, 70};
inline const sf::Color kTitleOutline{90, 45, 10};
inline const sf::Color kPanelFill{70, 42, 20, 228};
inline const sf::Color kPanelEdge{165, 115, 55};
inline const sf::Color kPanelInner{105, 68, 32};

// Text centered on "center". Returns the text width (handy for placing acorns)
inline float DrawCenteredText(sf::RenderWindow& window, const sf::Font& font, const std::string& str,
                              unsigned int size, sf::Vector2f center, sf::Color fill,
                              sf::Color outline = sf::Color::Transparent, float outlineSize = 0.f) {
    sf::Text text(font, str, size);
    text.setFillColor(fill);
    text.setOutlineColor(outline);
    text.setOutlineThickness(outlineSize);
    sf::FloatRect bounds = text.getLocalBounds();
    text.setOrigin(bounds.position + bounds.size / 2.f);
    text.setPosition(center);
    window.draw(text);
    return bounds.size.x;
}

// The acorn picture, centered on "center", scaled to the given height
inline void DrawAcorn(sf::RenderWindow& window, const sf::Texture& acornTexture, sf::Vector2f center, float height) {
    sf::Sprite acorn(acornTexture);
    sf::Vector2f textureSize(acornTexture.getSize());
    acorn.setOrigin(textureSize / 2.f);
    float scale = height / textureSize.y;
    acorn.setScale({scale, scale});
    acorn.setPosition(center);
    window.draw(acorn);
}

// The frozen last gameplay frame with a see-through black layer on top
inline void DrawFrozenBackground(sf::RenderWindow& window, const sf::Texture& snapshot) {
    window.setView(window.getDefaultView());
    sf::Sprite frozenGame(snapshot);
    window.draw(frozenGame);

    sf::RectangleShape dim(sf::Vector2f(window.getSize()));
    dim.setFillColor(sf::Color(0, 0, 0, 150));
    window.draw(dim);
}

// Wooden sign with a carved inner frame (same as the menu panel)
inline void DrawWoodPanel(sf::RenderWindow& window, const sf::FloatRect& rect, float inset = 15.f) {
    sf::RectangleShape panel(rect.size);
    panel.setPosition(rect.position);
    panel.setFillColor(kPanelFill);
    panel.setOutlineColor(kPanelEdge);
    panel.setOutlineThickness(7.f);
    window.draw(panel);

    sf::RectangleShape inner(rect.size - sf::Vector2f(2.f * inset, 2.f * inset));
    inner.setPosition(rect.position + sf::Vector2f(inset, inset));
    inner.setFillColor(sf::Color::Transparent);
    inner.setOutlineColor(kPanelInner);
    inner.setOutlineThickness(3.f);
    window.draw(inner);
}

// A menu-style button. When selected it turns gold and gets an acorn on each side.
inline void DrawWoodButton(sf::RenderWindow& window, const sf::Font& font, const sf::Texture& acorn,
                           const sf::FloatRect& rect, const std::string& label, unsigned int labelSize,
                           bool selected, float wiggle) {
    sf::RectangleShape button(rect.size);
    button.setPosition(rect.position);
    button.setFillColor(selected ? sf::Color(255, 190, 60) : sf::Color(115, 72, 35));
    button.setOutlineColor(selected ? sf::Color(255, 245, 205) : sf::Color(45, 26, 10));
    button.setOutlineThickness(5.f);
    window.draw(button);

    sf::Vector2f center = rect.getCenter();
    DrawCenteredText(window, font, label, labelSize, {center.x, center.y - 4.f}, selected ? sf::Color(70, 35, 10) : kCream);

    if (selected) {
        DrawAcorn(window, acorn, {rect.position.x - 40.f - wiggle, center.y}, 44.f);
        DrawAcorn(window, acorn, {rect.position.x + rect.size.x + 40.f + wiggle, center.y}, 44.f);
    }
}

// Keyboard + mouse handling for a column of buttons (same rules as the menu):
// Up/Down moves, Enter activates, hover highlights, click activates.
class ButtonList {
public:
    explicit ButtonList(int count) : mCount(count) {}
    int Selected() const { return mSelected; }

    // rects[i] is the clickable area of button i
    // Returns the index of the button activated this frame, or -1
    int Update(sf::RenderWindow& window, const InputComponent& input, const sf::FloatRect* rects) {
        if (JustPressed(input, sf::Keyboard::Scan::Up)) {
            mSelected = (mSelected + mCount - 1) % mCount;
        }
        if (JustPressed(input, sf::Keyboard::Scan::Down)) {
            mSelected = (mSelected + 1) % mCount;
        }
        bool activate = JustPressed(input, sf::Keyboard::Scan::Enter);

        sf::Vector2f mouse = window.mapPixelToCoords(sf::Mouse::getPosition(window), window.getDefaultView());
        bool mouseDown = window.hasFocus() && sf::Mouse::isButtonPressed(sf::Mouse::Button::Left);
        // On the very first frame we only record the mouse state, so a button that
        // was already held (or a mouse resting on a button) doesn't trigger anything
        bool mouseMoved = mStarted && mouse != mLastMouse;
        bool clicked = mStarted && mouseDown && !mWasMouseDown;
        mLastMouse = mouse;
        mWasMouseDown = mouseDown;
        mStarted = true;

        for (int i = 0; i < mCount; ++i) {
            if (!rects[i].contains(mouse)) {
                continue;
            }
            if (mouseMoved) mSelected = i;
            if (clicked) {
                mSelected = i;
                activate = true;
            }
        }
        return activate ? mSelected : -1;
    }

private:
    int mCount;
    int mSelected = 0;
    bool mWasMouseDown = false;
    bool mStarted = false;
    sf::Vector2f mLastMouse;
};

}  // namespace Ui
}  // namespace ECSEngine