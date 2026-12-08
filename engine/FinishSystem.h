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
#include "PauseSystem.h" // for JustPressed()
#include "ScoreComponent.h"
#include "SystemManager.h"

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
    FinishSystem(EntityID inputEntity, const std::string& fontPath, std::shared_ptr<sf::RenderWindow> window, bool* quitToMenu)
        : mInputEntity(inputEntity), mQuitToMenu(quitToMenu) {
        if (!mFont.openFromFile(fontPath)) {
            throw std::runtime_error("Could not load font: " + fontPath);
        }
        // Snapshot of the last gameplay frame (same trick as the pause scene)
        if (!mSnapshot.resize(window->getSize())) {
            throw std::runtime_error("Could not create finish snapshot texture");
        }
        mSnapshot.update(*window);
    }

    const std::string& GetName() const override {
        static std::string name("FinishSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        (void)engine;
        auto& entityManager = scene->GetEntityManager();
        InputComponent& input = entityManager.template GetComponent<InputComponent>(mInputEntity);

        // Enter: tell gameplay to leave too, then finish this scene
        if (JustPressed(input, sf::Keyboard::Scan::Enter)) {
            *mQuitToMenu = true;
            return kExit;
        }

        // Draw: frozen game, dark layer, text
        auto window = scene->GetWindowManager().GetWindow();
        window->setView(window->getDefaultView());

        sf::Sprite frozenGame(mSnapshot);
        window->draw(frozenGame);

        sf::RectangleShape dim(sf::Vector2f(window->getSize()));
        dim.setFillColor(sf::Color(0, 0, 0, 150));
        window->draw(dim);

        sf::Text title(mFont, "YOU WIN!", 72);
        title.setPosition({100.f, 200.f});
        title.setFillColor(sf::Color::Yellow);
        window->draw(title);

        sf::Text prompt(mFont, "Press Enter to return to the menu", 32);
        prompt.setPosition({100.f, 330.f});
        window->draw(prompt);

        return kContinue;
    }

private:
    EntityID mInputEntity;
    bool* mQuitToMenu;
    sf::Font mFont;
    sf::Texture mSnapshot;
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
    WinTriggerSystem(EntityID player, EntityID scoreEntity, const Rect& goal, int starsRequired, const std::string& fontPath)
        : mPlayer(player), mScoreEntity(scoreEntity), mGoal(goal),
          mStarsRequired(starsRequired), mFontPath(fontPath), mQuitToMenu(false) {
        if (!mFont.openFromFile(fontPath)) {
            throw std::runtime_error("Could not load font: " + fontPath);
        }
    }

    const std::string& GetName() const override {
        static std::string name("WinTriggerSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* engine,
                      SceneView<Components...>* scene) override {
        // 1. the finish scene asked us to leave -> finish gameplay too
        if (mQuitToMenu) {
            return kExit;
        }

        auto& em = scene->GetEntityManager();

        // 2. where is the player in the world?
        auto& location = em.template GetComponent<LocationComponent>(mPlayer);
        auto& collision = em.template GetComponent<CollisionComponent>(mPlayer);
        Rect playerBox = WorldBox(collision.collisionBox, location.loc);

        // 3. not touching the goal -> nothing to do
        if (!RectRect(playerBox, mGoal)) {
            return kContinue;
        }

        // 4. at the goal. Have we collected every star?
        int score = em.template GetComponent<ScoreComponent>(mScoreEntity).score;
        if (score >= mStarsRequired) {
            PushFinishScene<Components...>(engine, scene, mFontPath, &mQuitToMenu);
        } else {
            DrawHint(scene, score);  // not finished yet
        }
        return kContinue;
    }

private:
    // On-screen message while standing in the goal without all the stars
    void DrawHint(SceneView<Components...>* scene, int score) {
        auto window = scene->GetWindowManager().GetWindow();
        // The camera has moved the view. Switch to the plain view so the
        // text sits at a fixed spot on screen, then put the camera view back.
        sf::View cameraView = window->getView();
        window->setView(window->getDefaultView());

        std::string message = "Collect all the stars first! (" + std::to_string(score) + "/" + std::to_string(mStarsRequired) + ")";
        sf::Text text(mFont, message, 32);
        text.setPosition({220.f, 100.f});
        text.setFillColor(sf::Color::Yellow);
        window->draw(text);

        window->setView(cameraView);
    }

    EntityID mPlayer;
    EntityID mScoreEntity;
    Rect mGoal;
    int mStarsRequired;
    std::string mFontPath;
    bool mQuitToMenu;  // set to true by the finish scene
    sf::Font mFont;
};
}


