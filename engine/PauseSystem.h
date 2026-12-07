#pragma once

#include <memory>
#include <stdexcept>
#include <string>

#include <SFML/Graphics.hpp>

#include "InputComponent.h"
#include "KeyboardSystem.h"
#include "SystemManager.h"

// PauseTriggerSystem: lives in the gamplayscene. Ecs to open the pause scene
// PushPauseScene: build the pause scene and queue it on the engine
// PauseSystemm: lives in the pause scene. Ecs to close the pause scene
// The gameplay scene owns a bool "mQuitToMenu". If the player picks "Quit to menu", pause sets it to true
// and finishes. When gameplay runs again it sees the flag and finishes too, which brings back the main menu.

namespace ECSEngine {

// "Pressed" = down now but not down last frame
inline bool JustPressed(const InputComponent& input, sf::Keyboard::Scancode key) {
    size_t i = static_cast<size_t>(key);
    return input.keydown.test(i) && !input.lastKeydown.test(i);
}

// PauseSystem (runs inside the pause scene)
template <typename... Components>
class PauseSystem : public System<Components...> {
public:
    PauseSystem(EntityID inputEntity, const std::string& fontPath, std::shared_ptr<sf::RenderWindow> window, bool* quitToMenu)
        : mInputEntity(inputEntity), mQuitToMenu(quitToMenu), mSelected(0) {
        if (!mFont.openFromFile(fontPath)) {
            throw std::runtime_error("Could not load font: " + fontPath);
        }
        mOptions[0] = "Resume";
        mOptions[1] = "Quit to menu";

        // SNAPSHOT: copy what is currently on the window into a texture.
        // This constructor runs in the middle of the gameplay frame, after
        // gameplay has already drawn, so the window holds the last game image.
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
        auto& entityManager = scene->GetEntityManager();
        InputComponent& input = entityManager.template GetComponent<InputComponent>(mInputEntity);
        // 1. Esc to resume, Returning kExit finishes the pause scene, the engine pops it, and gameplay continues where it stopped
        if (JustPressed(input, sf::Keyboard::Scan::Escape)) {
            return kExit;
        }
        // 2. move the highlight (wraps around, same as the main menu)
        if (JustPressed(input, sf::Keyboard::Scan::Up)) {
            mSelected = (mSelected + kNumOptions - 1) % kNumOptions;
        }
        if (JustPressed(input, sf::Keyboard::Scan::Down)) {
            mSelected = (mSelected + 1) % kNumOptions;
        }
        // 3. Enter picks the highlighted option
        if (JustPressed(input, sf::Keyboard::Scan::Enter)) {
            if (mSelected == 0) { // if = 0, resume the game
                return kExit; // Resume
            }
            // otherwise, quite to menu
            *mQuitToMenu = true; // tell gameplay to leave also
            return kExit; // and finish the pause scene
        }
        // 4. Draw
        Draw(scene);
        return kContinue;
    }
private:
    static constexpr int kNumOptions = 2;
    void Draw(SceneView<Components...>* scene) {
        auto window = scene->GetWindowManager().GetWindow();
        window->setView(window->getDefaultView());

        // Layer 1: the frozen gameplay image
        sf::Sprite frozenGame(mSnapshot);
        window->draw(frozenGame);

        // Layer 2: a see-through black rectangle over the whole window 
        sf::RectangleShape dim(sf::Vector2f(window->getSize()));
        dim.setFillColor(sf::Color(0, 0, 0, 150));
        window->draw(dim);

        // Layer 3: text
        sf::Text title(mFont, "PAUSED", 64);
        title.setPosition({100.f, 150.f});
        window->draw(title);

        for (int i = 0; i < kNumOptions; ++i) {
            sf::Text text(mFont, mOptions[i], 36);
            text.setPosition({120.f, 300.f + 60.f * i});
            text.setFillColor(i == mSelected ? sf::Color::Yellow : sf::Color::White);
            window->draw(text);
        }
    }
    EntityID mInputEntity;
    bool* mQuitToMenu; // points at the flag owned by the gameplay scene
    int mSelected; // 0 = Resume, 1 = Quit to menu
    sf::Font mFont;
    sf::Texture mSnapshot; // the frozen last frame of gameplay
    std::string mOptions[kNumOptions];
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
    PauseTriggerSystem(EntityID inputEntity, const std::string& fontPath)
        : mInputEntity(inputEntity), mFontPath(fontPath), mQuitToMenu(false) {}

    const std::string& GetName() const override {
        static std::string name("PauseTriggerSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* engine,  SceneView<Components...>* scene) override {
        // 1: if the pause scene asked to quit, finish this scene. The engine pops us and the main menu shows again
        if (mQuitToMenu) {
            return kExit;
        }

        //  2: Esc opens the pause scene
        auto& entityManager = scene->GetEntityManager();
        InputComponent& input = entityManager.template GetComponent<InputComponent>(mInputEntity);
        if (JustPressed(input, sf::Keyboard::Scan::Escape)) { // if Esc was just pressed, push the pause scene on top of gameplay
            PushPauseScene<Components...>(engine, scene, mFontPath, &mQuitToMenu);
        }
        return kContinue; // otherwise, keep running gameplay
    }

private:
    EntityID mInputEntity;
    std::string mFontPath;
    bool mQuitToMenu; // set to true by the pause scene's "Quit to menu"
};
}