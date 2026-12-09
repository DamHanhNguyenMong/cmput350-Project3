#pragma once

#include <memory>
#include <stdexcept>
#include <string>

#include <SFML/Graphics.hpp>

#include "CollisionComponent.h"
#include "CollisionSystem.h"
#include "InputComponent.h"
#include "KeyboardSystem.h"
#include "LocationComponent.h"
#include "ScoreComponent.h"
#include "SystemManager.h"
#include "UIHelper.h"

// Win condition: the player must be standing in the goal zone AND the score must have reached the number of stars in the level
// WinTriggerSystem: in the GAMEPLAY scene. Checks the win condition
// PushFinishScene: builds the finish scene and queues it
// FinishSystem: in the FINISH scene. Shows "YOU WIN!", Enter -> menu
// Flow:
// Gameplay: goal reached + all stars -> push Finish (gameplay freezes)
// Finish: Enter -> sets the quit flag, returns kExit (popped)
// Gameplay: resumes, sees the flag, returns kExit (popped) -> menu is on top

namespace ECSEngine {
// FinishSystem (runs inside the finish scene)
template <typename... Components>
class FinishSystem : public System<Components...> {
public:
    FinishSystem(EntityID inputEntity, const std::string& resourcePath, std::shared_ptr<sf::RenderWindow> window, bool* quitToMenu)
        : mInputEntity(inputEntity), mQuitToMenu(quitToMenu), mButtons(1), mFrame(0) {
        if (!mFont.openFromFile(resourcePath + "font.ttf")) {
            throw std::runtime_error("Could not load font: " + resourcePath + "font.ttf");
        }
        if (!mAcorn.loadFromFile(resourcePath + "ACORN.png")) {
            throw std::runtime_error("Could not load: " + resourcePath + "ACORN.png");
        }
        // Snapshot of the last gameplay frame (same trick as the pause scene)
        if (!mSnapshot.resize(window->getSize())) {
            throw std::runtime_error("Could not create finish snapshot texture");
        }
        mSnapshot.update(*window);

        MakeConfetti(sf::Vector2f(window->getSize()));
    }

    const std::string& GetName() const override {
        static std::string name("FinishSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        (void)engine;
        auto window = scene->GetWindowManager().GetWindow();
        window->setView(window->getDefaultView());

        auto& entityManager = scene->GetEntityManager();
        InputComponent& input = entityManager.template GetComponent<InputComponent>(mInputEntity);

        sf::FloatRect button = ButtonRect(*window);
        if (mButtons.Update(*window, input, &button) == 0) {
            *mQuitToMenu = true;  // tell gameplay to leave too
            return kExit;
        }

        Draw(*window, button);
        return kContinue;
    }

private:
    static constexpr float kPanelWidth = 560.f;
    static constexpr float kPanelHeight = 360.f;
    static constexpr float kButtonWidth = 360.f;
    static constexpr float kButtonHeight = 72.f;
    static constexpr int kConfettiCount = 160;

    static float PanelTop(const sf::RenderWindow& window) {
        return (window.getSize().y - kPanelHeight) / 2.f;
    }
    static sf::FloatRect ButtonRect(const sf::RenderWindow& window) {
        float centerX = window.getSize().x / 2.f;
        return sf::FloatRect({centerX - kButtonWidth / 2.f, PanelTop(window) + 215.f}, {kButtonWidth, kButtonHeight});
    }

    // Little colored paper pieces scattered over the screen. Built once with a
    // fixed seed, so they stay still and look the same every time.
    void MakeConfetti(sf::Vector2f area) {
        const sf::Color colors[] = {Ui::kGold, sf::Color(230, 70, 60), sf::Color(90, 190, 90),
            sf::Color(80, 160, 230), sf::Color(240, 120, 180), Ui::kCream};
        std::mt19937 rng(2024);
        std::uniform_real_distribution<float> x(0.f, area.x), y(0.f, area.y);
        std::uniform_real_distribution<float> w(6.f, 14.f), h(3.f, 7.f), angle(0.f, 360.f);
        std::uniform_int_distribution<int> pick(0, 5);

        for (int i = 0; i < kConfettiCount; ++i) {
            sf::RectangleShape piece({w(rng), h(rng)});
            piece.setOrigin(piece.getSize() / 2.f);
            piece.setPosition({x(rng), y(rng)});
            piece.setRotation(sf::degrees(angle(rng)));
            piece.setFillColor(colors[pick(rng)]);
            mConfetti.push_back(piece);
        }
    }

    void Draw(sf::RenderWindow& window, const sf::FloatRect& button) {
        float centerX = window.getSize().x / 2.f;
        float top = PanelTop(window);

        // Frozen game + dark layer, then confetti on top of it
        Ui::DrawFrozenBackground(window, mSnapshot);
        for (const auto& piece : mConfetti) {
            window.draw(piece);
        }

        // Wooden sign
        Ui::DrawWoodPanel(window, sf::FloatRect({centerX - kPanelWidth / 2.f, top}, {kPanelWidth, kPanelHeight}));
        // Red ribbon across the top of the sign, wider than the sign
        float ribbonWidth = kPanelWidth + 80.f;
        sf::RectangleShape ribbon({ribbonWidth, 110.f});
        ribbon.setPosition({centerX - ribbonWidth / 2.f, top + 20.f});
        ribbon.setFillColor(sf::Color(190, 55, 45));
        ribbon.setOutlineColor(Ui::kGold);
        ribbon.setOutlineThickness(5.f);
        window.draw(ribbon);

        // "YOU WIN!" on the ribbon, with a big acorn on each side
        float titleY = top + 72.f;
        float titleWidth = Ui::DrawCenteredText(window, mFont, "YOU WIN!", 88, {centerX, titleY}, Ui::kGold, Ui::kTitleOutline, 8.f);
        Ui::DrawAcorn(window, mAcorn, {centerX - titleWidth / 2.f - 55.f, titleY}, 70.f);
        Ui::DrawAcorn(window, mAcorn, {centerX + titleWidth / 2.f + 55.f, titleY}, 70.f);

        Ui::DrawCenteredText(window, mFont, "You found every acorn!", 30, {centerX, top + 170.f}, Ui::kCream);

        // The single button, always highlighted
        float wiggle = std::sin(mFrame * 0.12f) * 5.f;
        Ui::DrawWoodButton(window, mFont, mAcorn, button, "BACK TO MENU", 36, true, wiggle);

        Ui::DrawCenteredText(window, mFont, "Press Enter or click", 20, {centerX, top + kPanelHeight - 32.f}, Ui::kCream);
    }

    EntityID mInputEntity;
    bool* mQuitToMenu;
    Ui::ButtonList mButtons;
    int mFrame;
    sf::Font mFont;
    sf::Texture mAcorn;
    sf::Texture mSnapshot;
    std::vector<sf::RectangleShape> mConfetti;
};

// PushFinishScene: build the finish scene and queue it
template <typename... Components>
void PushFinishScene(EngineView<Components...>* engine, SceneView<Components...>* currentScene,
                     const std::string& fontPath, bool* quitToMenu) {
    auto window = currentScene->GetWindowManager().GetWindow();
    auto finish = engine->MakeScene();

    auto& entityManager = finish->GetEntityManager();
    EntityID input = entityManager.CreateEntity("finishInput");
    entityManager.AddComponent(input, InputComponent{input});

    auto& systems = finish->GetSystemManager();
    systems.AddSystem(std::make_unique<KeyboardSystem<Components...>>());
    systems.AddSystem(std::make_unique<FinishSystem<Components...>>(input, fontPath, window, quitToMenu));

    engine->AddScene(finish);
}

// WinTriggerSystem (add to the GAMEPLAY scene, just BEFORE PauseTriggerSystem)
template <typename... Components>
class WinTriggerSystem : public System<Components...> {
public:
    // goal: rectangle in WORLD coordinates; touching it counts as "reached"
    // starsRequired: score needed to win (total stars in the level)
    WinTriggerSystem(EntityID player, EntityID scoreEntity, const Rect& goal, int acornsRequired, const std::string& resourcePath)
        : mPlayer(player), mScoreEntity(scoreEntity), mGoal(goal), mAcornsRequired(acornsRequired), mResourcePath(resourcePath), mQuitToMenu(false) {
        if (!mFont.openFromFile(resourcePath + "font.ttf")) {
            throw std::runtime_error("Could not load font: " + resourcePath + "font.ttf");
        }
        if (!mAcorn.loadFromFile(resourcePath + "ACORN.png")) {
            throw std::runtime_error("Could not load: " + resourcePath + "ACORN.png");
        }
    }

    const std::string& GetName() const override {
        static std::string name("WinTriggerSystem");
        return name;
    }
    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        // 1. the finish scene asked us to leave -> finish gameplay too
        if (mQuitToMenu) {
            return kExit;
        }
        auto& em = scene->GetEntityManager();

        // 2. where is the player in the world?
        auto& location = em.template GetComponent<LocationComponent>(mPlayer);
        auto& collision = em.template GetComponent<CollisionComponent>(mPlayer);
        Rect playerBox = WorldBox(collision.collisionBox, location.loc);

        auto& shm = scene->GetShaderManager();
        int score = em.template GetComponent<ScoreComponent>(mScoreEntity).score;
        shm.GetShader("door")->setUniform("tint", score >= mAcornsRequired ? 1.0f : 0.0f);  // set door shader

        // 3. not touching the goal -> nothing to do
        if (!RectRect(playerBox, mGoal)) {
            return kContinue;
        }

        // 4. at the goal. Have we collected every acorn?
        if (score >= mAcornsRequired) {
            PushFinishScene<Components...>(engine, scene, mResourcePath, &mQuitToMenu);
        } else {
            DrawBanner(scene, score);
        }
        return kContinue;
    }

private:
    // Wooden banner at the top of the screen while standing in the goal without all the acorns
    void DrawBanner(SceneView<Components...>* scene, int score) {
        auto window = scene->GetWindowManager().GetWindow();
        // The camera has moved the view. Switch to the plain view so the banner
        // sits at a fixed spot on screen, then put the camera view back.
        sf::View cameraView = window->getView();
        window->setView(window->getDefaultView());

        float centerX = window->getSize().x / 2.f;
        sf::FloatRect rect({centerX - 330.f, 16.f}, {660.f, 76.f});
        Ui::DrawWoodPanel(*window, rect, 8.f);

        std::string message = "Collect all the acorns first!  " + std::to_string(score) + " / " + std::to_string(mAcornsRequired);
        float middleY = rect.position.y + rect.size.y / 2.f;
        Ui::DrawCenteredText(*window, mFont, message, 30, {centerX, middleY - 4.f}, Ui::kGold, Ui::kTitleOutline, 3.f);
        Ui::DrawAcorn(*window, mAcorn, {rect.position.x + 40.f, middleY}, 46.f);
        Ui::DrawAcorn(*window, mAcorn, {rect.position.x + rect.size.x - 40.f, middleY}, 46.f);

        window->setView(cameraView);
    }

    EntityID mPlayer;
    EntityID mScoreEntity;
    Rect mGoal;
    int mAcornsRequired;
    std::string mResourcePath;
    bool mQuitToMenu;  // set to true by the finish scene
    sf::Font mFont;
    sf::Texture mAcorn;
};
}


