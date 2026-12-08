#pragma once

#include <stdexcept>
#include <string>

#include <SFML/Graphics.hpp>

#include "InputComponent.h"
#include "SystemManager.h"

namespace ECSEngine {
// MenuSystem: the whole menu scene in one system
// Up/Down -> move the hightlight
// Enter -> activiate the hightlighted option
// "Start" -> build and push the gameplay scene
// "Quit" -> finish this scene (stack becomes empty, engine exits)
template <typename... Components>
class MenuSystem : public System<Components...> {
public:
    // Builds the gameplay scene and calls AddScene()
    using StartGameFunction = void (*)(EngineView<Components...>*);

    MenuSystem(EntityID inputEntity, const std::string& resourcePath, StartGameFunction startGame)
        : mInputEntity(inputEntity), mStartGame(startGame), mSelected(0), mFrame(0), mWasMouseDown(false), mLastMouse(-1.f, -1.f) {
        // The font must stay alive as long as we draw text with it, so it is a member of this class
        if (!mFont.openFromFile(resourcePath + "font.ttf")) {
            throw std::runtime_error("Could not load font: " + resourcePath + "font.ttf");
        }
        if (!mTiles.loadFromFile(resourcePath + "spritesheet-tiles-default.png")) {
            throw std::runtime_error("Could not load: " + resourcePath + "spritesheet-tiles-default.png");
        }
        if (!mAcorn.loadFromFile(resourcePath + "ACORN.png")) {
            throw std::runtime_error("Could not load: " + resourcePath + "ACORN.png");
        }
        if (!mSquirrel.loadFromFile(resourcePath + "squirrel/idle.png")) {
            throw std::runtime_error("Could not load: " + resourcePath + "squirrel/idle.png");
        }
        mOptions[0] = "START";
        mOptions[1] = "QUIT";
    }
    const std::string& GetName() const override {
        static std::string name("MenuSystem");
        return name;
    }
    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        ++mFrame;  // counts frames, drives the animations

        auto window = scene->GetWindowManager().GetWindow();
        // Plain pixel view (gameplay may have moved the camera). The mouse position is converted with this same view, so do it first
        window->setView(window->getDefaultView());
        float centerX = window->getSize().x / 2.0f;
        // 1: get the keyboard state that KeyboardSystem filled in
        auto& entityManager = scene->GetEntityManager();
        InputComponent& input = entityManager.template GetComponent<InputComponent>(mInputEntity);

        // 2: move the highlight
        // "% kNumOptions" wraps around: going up from the first option ands on the last one, and the other way round.
        if (WasPressed(input, sf::Keyboard::Scan::Up)) {
            mSelected = (mSelected + kNumOptions - 1) % kNumOptions;
        }
        if (WasPressed(input, sf::Keyboard::Scan::Down)) {
            mSelected = (mSelected + 1) % kNumOptions;
        }
        bool activate = WasPressed(input, sf::Keyboard::Scan::Enter);

        // 3: mousse: hover highlights, click activates. The mouse position is in pixels, not world coordinates, so we use the default view
        sf::Vector2f mouse = window->mapPixelToCoords(sf::Mouse::getPosition(*window), window->getDefaultView());
        bool mouseMoved = (mouse != mLastMouse); // hover only counts when the mouse moves, so it doesn't fight with the keyboard
        mLastMouse = mouse;

        // A click = button down now, but not down last frame
        bool mouseDown = window->hasFocus() && sf::Mouse::isButtonPressed(sf::Mouse::Button::Left);
        bool clicked = mouseDown && !mWasMouseDown;
        mWasMouseDown = mouseDown;

        for (int i = 0; i < kNumOptions; ++i) {
            if (!ButtonRect(centerX, i).contains(mouse)) {
                continue;
            }
            if (mouseMoved) mSelected = i; // hover: highlight this button
            if (clicked) { // click: choose it and activate
                mSelected = i;
                activate = true;
            }
        }

        // 4: act on the chosen button
        if (activate) {
            if (mSelected == 0) {
                // START: queue the gameplay scene. It begins next frame, 
                // on top of this menu. The menu is frozen until gameplay finishes
                mStartGame(engine);
            } else {
                // QUIT: returning kExit finishes this scene
                return kExit;
            }
        }

        // 5: draw everything
        Draw(*window);
        return kContinue;
    }
private:
    static constexpr int kNumOptions = 2;
    // Layout, in pixels (designed for the 1024 x 768 window)
    static constexpr float kPanelWidth = 600.f;
    static constexpr float kPanelTop = 60.f;
    static constexpr float kPanelHeight = 560.f;
    static constexpr float kButtonWidth = 320.f;
    static constexpr float kButtonHeight = 68.f;
    static constexpr float kButtonFirstTop = 290.f;
    static constexpr float kButtonSpacing = 86.f;

    // Tiles in spritesheet-tiles-default.png (each 64 x 64)
    static constexpr int kBarkA[2] = {128, 128}; // tree bark
    static constexpr int kBarkB[2] = {128, 192}; // tree bark (variant)
    static constexpr int kGroundTop[2] = {192, 192};
    static constexpr int kGroundFill[2] = {192, 384};
    // "Pressed" means down now but not down last frame. Holding a key therefore only counts once.
    static bool WasPressed(const InputComponent& input, sf::Keyboard::Scancode key) {
        size_t i = static_cast<size_t>(key);
        return input.keydown.test(i) && !input.lastKeydown.test(i);
    }
    // The clickable area of button number "index"
    static sf::FloatRect ButtonRect(float centerX, int index) {
        return sf::FloatRect({centerX - kButtonWidth / 2.0f, kButtonFirstTop + kButtonSpacing * index},
                             {kButtonWidth, kButtonHeight});
    }
    // Drawing helpers
    void DrawCircle(sf::RenderWindow& window, float x, float y, float radius, sf::Color color) {
        sf::CircleShape circle(radius);
        circle.setOrigin({radius, radius}); // so x, y is the CENTER
        circle.setPosition({x, y});
        circle.setFillColor(color);
        window.draw(circle);
    }

    // One 64 x 64 tile from the tile sheet, top-left corner at (x, y)
    void DrawTile(sf::RenderWindow& window, const int source[2], float x, float y) {
        sf::Sprite tile(mTiles);
        tile.setTextureRect(sf::IntRect({source[0], source[1]}, {64, 64}));
        tile.setPosition({x, y});
        window.draw(tile);
    }

    // Text centered on (cx, cy). Returns the text width (used to place acorns).
    float DrawCenteredText(sf::RenderWindow& window, const std::string& str, unsigned int size,
                           float cx, float cy, sf::Color fill,
                           sf::Color outline = sf::Color::Transparent, float outlineSize = 0.f) {
        sf::Text text(mFont, str, size);
        text.setFillColor(fill);
        text.setOutlineColor(outline);
        text.setOutlineThickness(outlineSize);
        sf::FloatRect bounds = text.getLocalBounds();
        // Move the text's origin to its middle, then place that middle at (cx, cy)
        text.setOrigin({bounds.position.x + bounds.size.x / 2.0f, bounds.position.y + bounds.size.y / 2.0f});
        text.setPosition({cx, cy});
        window.draw(text);
        return bounds.size.x;
    }

    // The acorn picture, centered on (x, y), scaled to the given height
    // Scaling by height means any size of ACORN.png works
    void DrawAcorn(sf::RenderWindow& window, float x, float y, float height) {
        sf::Sprite acorn(mAcorn);
        sf::Vector2f textureSize(mAcorn.getSize());
        acorn.setOrigin(textureSize / 2.0f);
        float scale = height / textureSize.y;
        acorn.setScale({scale, scale});
        acorn.setPosition({x, y});
        window.draw(acorn);
    }
    void Draw(sf::RenderWindow& window) {
        float width = static_cast<float>(window.getSize().x);
        float height = static_cast<float>(window.getSize().y);
        float centerX = width / 2.0f;
        float groundY = height - 128.0f; // top of the ground (2 tile rows tall)

        DrawSky(window, width, height);
        DrawFarTrees(window, width, groundY);
        DrawTrunk(window, 0.0f, groundY); // left trunk
        DrawTrunk(window, width - 128.0f, groundY); // right trunk
        DrawCanopy(window, width);
        DrawGround(window, width, groundY);

        DrawPanel(window, centerX);
        DrawTitleAndText(window, centerX);
        DrawButtons(window, centerX);
        DrawCharacters(window, width, groundY);

        // Small hint at the very bottom, on the ground
        DrawCenteredText(window, "Up / Down + Enter, or click a button", 20, centerX,
                         height - 30.0f, sf::Color(250, 235, 200), sf::Color(40, 20, 5), 3.0f);
    }

    // Sky: a vertical gradient. Each corner has its own color and the
    // graphics card blends between them.
    void DrawSky(sf::RenderWindow& window, float width, float height) {
        sf::Color top(110, 185, 230);
        sf::Color bottom(210, 238, 240);
        sf::VertexArray sky(sf::PrimitiveType::TriangleStrip, 4);
        sky[0].position = {0.0f, 0.0f};
        sky[0].color = top;
        sky[1].position = {width, 0.0f};
        sky[1].color = top;
        sky[2].position = {0.0f, height};
        sky[2].color = bottom;
        sky[3].position = {width, height};
        sky[3].color = bottom;
        window.draw(sky);
    }

    // Two rows of overlapping round bushes far away: pale, then a bit darker
    void DrawFarTrees(sf::RenderWindow& window, float width, float groundY) {
        for (int i = 0; i * 110 < width + 110; ++i) {
            float radius = 95.0f + (i % 3) * 14.0f;
            DrawCircle(window, i * 110.0f - 20.0f, groundY - 55.0f - (i % 2) * 28.0f, radius,
                       sf::Color(150, 200, 155));
        }
        for (int i = 0; i * 130 < width + 130; ++i) {
            float radius = 80.0f + (i % 2) * 18.0f;
            DrawCircle(window, i * 130.0f + 30.0f, groundY - 5.0f, radius, sf::Color(105, 168, 118));
        }
    }

    // A big tree trunk, 2 tiles wide, built from stacked bark tiles
    void DrawTrunk(sf::RenderWindow& window, float x, float groundY) {
        for (int row = 0; row * 64.0f < groundY; ++row) {
            for (int col = 0; col < 2; ++col) {
                // Alternate two bark tiles so the trunk doesn't look repeated
                const int* tile = ((row + col) % 2 == 0) ? kBarkA : kBarkB;
                DrawTile(window, tile, x + col * 64.0f, row * 64.0f);
            }
        }
    }

    // Leaves across the top: dark green circles with lighter ones on top
    void DrawCanopy(sf::RenderWindow& window, float width) {
        for (int i = 0; i * 85 < width + 85; ++i) {
            float x = i * 85.0f - 20.0f;
            float y = 4.0f + 18.0f * ((i * 5) % 3);
            DrawCircle(window, x, y, 78.0f + 10.0f * ((i * 7) % 3), sf::Color(38, 108, 58));
        }
        for (int i = 0; i * 85 < width + 85; ++i) {
            float x = i * 85.0f + 12.0f;
            float y = 10.0f + 16.0f * ((i * 3) % 3);
            DrawCircle(window, x, y, 46.0f, sf::Color(72, 150, 82));
        }
    }

    // Ground: a row of grass-top tiles with a row of dirt tiles below
    void DrawGround(sf::RenderWindow& window, float width, float groundY) {
        for (int col = 0; col * 64.0f < width; ++col) {
            DrawTile(window, kGroundTop, col * 64.0f, groundY);
            DrawTile(window, kGroundFill, col * 64.0f, groundY + 64.0f);
        }
    }

    // Wooden sign in the middle that holds the title, text and buttons
    void DrawPanel(sf::RenderWindow& window, float centerX) {
        sf::RectangleShape panel(sf::Vector2f(kPanelWidth, kPanelHeight));
        panel.setPosition({centerX - kPanelWidth / 2.0f, kPanelTop});
        panel.setFillColor(sf::Color(70, 42, 20, 228));
        panel.setOutlineColor(sf::Color(165, 115, 55));
        panel.setOutlineThickness(7.0f);
        window.draw(panel);

        // A thinner frame inside, like a carved border
        sf::RectangleShape inner(sf::Vector2f(kPanelWidth - 30.0f, kPanelHeight - 30.0f));
        inner.setPosition({centerX - kPanelWidth / 2.0f + 15.0f, kPanelTop + 15.0f});
        inner.setFillColor(sf::Color::Transparent);
        inner.setOutlineColor(sf::Color(105, 68, 32));
        inner.setOutlineThickness(3.0f);
        window.draw(inner);
    }

    void DrawTitleAndText(sf::RenderWindow& window, float centerX) {
        // Title, with an acorn on each side
        float titleY = kPanelTop + 80.0f;
        float titleWidth = DrawCenteredText(window, "ACORN HUNT", 72, centerX, titleY, sf::Color(255, 205, 70), sf::Color(90, 45, 10), 8.0f);
        DrawAcorn(window, centerX - titleWidth / 2.0f - 48.0f, titleY, 62.0f);
        DrawAcorn(window, centerX + titleWidth / 2.0f + 48.0f, titleY, 62.0f);

        // Short description, two lines
        sf::Color cream(250, 235, 200);
        DrawCenteredText(window, "Collect all the acorns", 28, centerX, 205.0f, cream);
        DrawCenteredText(window, "and reach the goal to win!", 28, centerX, 241.0f, cream);

        // How to play
        DrawCenteredText(window, "HOW TO PLAY", 24, centerX, 500.0f, sf::Color(255, 205, 70));
        DrawCenteredText(window, "<  >  Move          Z  Jump", 24, centerX, 534.0f, cream);
        DrawCenteredText(window, "C  Dash          Esc  Pause", 24, centerX, 566.0f, cream);
    }

    void DrawButtons(sf::RenderWindow& window, float centerX) {
        for (int i = 0; i < kNumOptions; ++i) {
            bool selected = (i == mSelected);
            sf::FloatRect rect = ButtonRect(centerX, i);

            // Button body: bright when selected, dark wood otherwise
            sf::RectangleShape button(rect.size);
            button.setPosition(rect.position);
            button.setFillColor(selected ? sf::Color(255, 190, 60) : sf::Color(115, 72, 35));
            button.setOutlineColor(selected ? sf::Color(255, 245, 205) : sf::Color(45, 26, 10));
            button.setOutlineThickness(5.0f);
            window.draw(button);

            // Label in the middle of the button
            DrawCenteredText(window, mOptions[i], 40, rect.position.x + rect.size.x / 2.0f,
                             rect.position.y + rect.size.y / 2.0f - 4.0f,
                             selected ? sf::Color(70, 35, 10) : sf::Color(250, 235, 200));

            // Acorns on both sides of the selected button, wiggling a little
            if (selected) {
                float wiggle = std::sin(mFrame * 0.12f) * 5.0f;
                float middleY = rect.position.y + rect.size.y / 2.0f;
                DrawAcorn(window, rect.position.x - 40.0f - wiggle, middleY, 44.0f);
                DrawAcorn(window, rect.position.x + rect.size.x + 40.0f + wiggle, middleY, 44.0f);
            }
        }
    }

    // The squirrel (left) and a little pile of acorns (right), in front of the trunks
    void DrawCharacters(sf::RenderWindow& window, float width, float groundY) {
        // Squirrel: idle.png is 2 frames, each 192 x 192, with the animal in an
        // 81 x 69 area starting at (45, 75) inside each frame. We cut out only
        // that area, and swap frames every 30 frames (0.5 s at 60 fps)
        int frame = (mFrame / 30) % 2;
        sf::Sprite squirrel(mSquirrel);
        squirrel.setTextureRect(sf::IntRect({192 * frame + 45, 75}, {81, 69}));
        squirrel.setOrigin({0.0f, 69.0f}); // bottom-left corner = its feet
        squirrel.setScale({2.0f, 2.0f}); // whole-number scale keeps pixels crisp
        squirrel.setPosition({40.0f, groundY + 10.0f}); // standing on the ground
        window.draw(squirrel);

        // Acorn pile: two on the ground and one on top
        DrawAcorn(window, width - 100.0f, groundY - 20.0f, 42.0f);
        DrawAcorn(window, width - 55.0f, groundY - 20.0f, 42.0f);
        DrawAcorn(window, width - 78.0f, groundY - 58.0f, 42.0f);
    }

    EntityID mInputEntity; // the entity that owns this scene's InputComponent
    StartGameFunction mStartGame; // called when START is chosen
    int mSelected; // 0 = START, 1 = QUIT
    int mFrame; // frames since the menu opened (for animation)
    bool mWasMouseDown; // mouse button state last frame (to detect a click)
    sf::Vector2f mLastMouse; // mouse position last frame (to detect movement)
    sf::Font mFont;
    sf::Texture mTiles; // spritesheet-tiles-default.png
    sf::Texture mAcorn; // ACORN.png
    sf::Texture mSquirrel; // squirrel/idle.png
    std::string mOptions[kNumOptions];
};
}
