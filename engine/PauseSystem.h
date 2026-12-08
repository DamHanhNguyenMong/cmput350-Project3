#pragma once

#include <memory>
#include <stdexcept>
#include <string>

#include <SFML/Graphics.hpp>

#include "InputComponent.h"
#include "KeyboardSystem.h"
#include "SystemManager.h"
#include "UIHelper.h"

// PauseTriggerSystem: lives in the gamplayscene. Ecs to open the pause scene
// PushPauseScene: build the pause scene and queue it on the engine
// PauseSystemm: lives in the pause scene. Ecs to close the pause scene
// The gameplay scene owns a bool "mQuitToMenu". If the player picks "Quit to menu", pause sets it to true
// and finishes. When gameplay runs again it sees the flag and finishes too, which brings back the main menu.

namespace ECSEngine {

// PauseSystem (runs inside the pause scene)
template <typename... Components>
class PauseSystem : public System<Components...> {
public:
    PauseSystem(EntityID inputEntity, const std::string& resourcePath, std::shared_ptr<sf::RenderWindow> window, bool* quitToMenu)
        : mInputEntity(inputEntity), mQuitToMenu(quitToMenu), mButtons(kNumOptions), mFrame(0) {
        if (!mFont.openFromFile(resourcePath + "font.ttf")) {
            throw std::runtime_error("Could not load font: " + resourcePath + "font.ttf");
        }
        if (!mAcorn.loadFromFile(resourcePath + "ACORN.png")) {
            throw std::runtime_error("Could not load: " + resourcePath + "ACORN.png");
        }
        // SNAPSHOT: this runs in the middle of the gameplay frame, after gameplay
        // has drawn, so the window holds the last game image
        if (!mSnapshot.resize(window->getSize())) {
            throw std::runtime_error("Could not create pause snapshot texture");
        }
        mSnapshot.update(*window);
    }
    const std::string& GetName() const override {
        static std::string name("PauseSystem");
        return name;
    }
    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        (void)engine;
        ++mFrame;
        auto window = scene->GetWindowManager().GetWindow();
        window->setView(window->getDefaultView());

        auto& entityManager = scene->GetEntityManager();
        InputComponent& input = entityManager.template GetComponent<InputComponent>(mInputEntity);

        // Esc resumes right away
        if (JustPressed(input, sf::Keyboard::Scan::Escape)) {
            return kExit;
        }

        sf::FloatRect rects[kNumOptions];
        for (int i = 0; i < kNumOptions; ++i) {
            rects[i] = ButtonRect(*window, i);
        }

        int chosen = mButtons.Update(*window, input, rects);
        if (chosen == 0) { // RESUME
            return kExit;
        }
        if (chosen == 1) { // QUIT TO MENU
            *mQuitToMenu = true; // tell gameplay to leave too
            return kExit;
        }

        Draw(*window, rects);
        return kContinue;
    }
private:
    static constexpr int kNumOptions = 2;
    static constexpr float kPanelWidth = 500.f;
    static constexpr float kPanelHeight = 380.f;
    static constexpr float kButtonWidth = 320.f;
    static constexpr float kButtonHeight = 68.f;
    static constexpr float kButtonFirstOffset = 150.f; // from the top of the panel
    static constexpr float kButtonSpacing = 86.f;

    static float PanelTop(const sf::RenderWindow& window) {
        return (window.getSize().y - kPanelHeight) / 2.f;
    }

    static sf::FloatRect ButtonRect(const sf::RenderWindow& window, int index) {
        float centerX = window.getSize().x / 2.f;
        return sf::FloatRect({centerX - kButtonWidth / 2.f,
                              PanelTop(window) + kButtonFirstOffset + kButtonSpacing * index},
                             {kButtonWidth, kButtonHeight});
    }

    void Draw(sf::RenderWindow& window, const sf::FloatRect* rects) {
        float centerX = window.getSize().x / 2.f;
        float top = PanelTop(window);

        // Layer 1 + 2: frozen game, dark layer
        Ui::DrawFrozenBackground(window, mSnapshot);

        // Layer 3: wooden sign
        Ui::DrawWoodPanel(window, sf::FloatRect({centerX - kPanelWidth / 2.f, top}, {kPanelWidth, kPanelHeight}));

        // Title with an acorn on each side
        float titleY = top + 75.f;
        float titleWidth = Ui::DrawCenteredText(window, mFont, "PAUSED", 64, {centerX, titleY}, Ui::kGold, Ui::kTitleOutline, 7.f);
        Ui::DrawAcorn(window, mAcorn, {centerX - titleWidth / 2.f - 42.f, titleY}, 52.f);
        Ui::DrawAcorn(window, mAcorn, {centerX + titleWidth / 2.f + 42.f, titleY}, 52.f);

        // Buttons
        float wiggle = std::sin(mFrame * 0.12f) * 5.f;
        for (int i = 0; i < kNumOptions; ++i) {
            Ui::DrawWoodButton(window, mFont, mAcorn, rects[i], kLabels[i], 34, i == mButtons.Selected(), wiggle);
        }
        // Small hint at the bottom of the sign
        Ui::DrawCenteredText(window, mFont, "Esc to resume", 20, {centerX, top + kPanelHeight - 32.f}, Ui::kCream);
    }

    static constexpr const char* kLabels[kNumOptions] = {"RESUME", "QUIT TO MENU"};

    EntityID mInputEntity;
    bool* mQuitToMenu; // points at the flag owned by the gameplay scene
    Ui::ButtonList mButtons; // 0 = Resume, 1 = Quit to menu
    int mFrame; // for the acorn wiggle
    sf::Font mFont;
    sf::Texture mAcorn;
    sf::Texture mSnapshot; // the frozen last frame of gameplay
};
// PushPauseScene: build the pause scene and queue it
template <typename... Components>
void PushPauseScene(EngineView<Components...>* engine, SceneView<Components...>* currentScene, const std::string& fontPath, bool* quitToMenu) {
    auto window = currentScene->GetWindowManager().GetWindow();

    auto pause = engine->MakeScene(); // make a new scene for the pause menu

    // Like every scene that reads keys, it needs its own InputComponent
    auto& entityManager = pause->GetEntityManager();
    EntityID input = entityManager.CreateEntity("pauseInput");
    entityManager.AddComponent(input, InputComponent{input}); // add an InputComponent to the new entity, so the pause scene can read keys

    // Order: read keys first, then use them
    auto& systems = pause->GetSystemManager();
    systems.AddSystem(std::make_unique<KeyboardSystem<Components...>>());
    systems.AddSystem( std::make_unique<PauseSystem<Components...>>(input, fontPath, window, quitToMenu));
    
    engine->AddScene(pause); // starts next frame, on top of gameplay
}
// PauseTriggerSystem (add this to the GAMEPLAY scene, as the LAST system)
template <typename... Components>
class PauseTriggerSystem : public System<Components...> {
public:
    PauseTriggerSystem(EntityID inputEntity, const std::string& resourcePath)
        : mInputEntity(inputEntity), mResourcePath(resourcePath), mQuitToMenu(false) {}

    const std::string& GetName() const override {
        static std::string name("PauseTriggerSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        // 1: the pause scene asked to quit -> finish this scene, the menu shows again
        if (mQuitToMenu) {
            return kExit;
        }
        // 2: Esc opens the pause scene
        auto& entityManager = scene->GetEntityManager();
        InputComponent& input = entityManager.template GetComponent<InputComponent>(mInputEntity);
        if (JustPressed(input, sf::Keyboard::Scan::Escape)) {
            PushPauseScene<Components...>(engine, scene, mResourcePath, &mQuitToMenu);
        }
        return kContinue;
    }

private:
    EntityID mInputEntity;
    std::string mResourcePath;
    bool mQuitToMenu; // set to true by the pause scene's "Quit to menu"
};
}