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

    MenuSystem(EntityID inputEntity, const std::string& fontPath, StartGameFunction startGame)
        : mInputEntity(inputEntity), mStartGame(startGame), mSelected(0) {
        // The font must stay alive as long as we draw text with it, so it is a member of this class
        if (!mFont.openFromFile(fontPath)) {
            throw std::runtime_error("Could not load font: " + fontPath);
        }
        mOptions[0] = "Start";
        mOptions[1] = "Quit";
    }
    const std::string& GetName() const override {
        static std::string name("MenuSystem");
        return name;
    }
    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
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

        // 3: act on Enter
        if (WasPressed(input, sf::Keyboard::Scan::Enter)) {
            if (mSelected == 0) {
                // 0 means start. Queue the gameplay scene and stay on the menu scene. 
                // The gameplay scene will run until it finishes, then we return here and finish the menu scene also
                mStartGame(engine);
            } else {
                // Quit: returning kExit finishes this scene
                return kExit;
            }
        }

        // 4: draw
        Draw(scene);
        return kContinue;
    }
private:
    static constexpr int kNumOptions = 2;
    // "Pressed" means down now but not down last frame. Holding a key therefore only counts once.
    static bool WasPressed(const InputComponent& input, sf::Keyboard::Scancode key) {
        size_t i = static_cast<size_t>(key);
        return input.keydown.test(i) && !input.lastKeydown.test(i);
    }
    void Draw(SceneView<Components...>* scene) {
        auto window = scene->GetWindowManager().GetWindow();

        // Reset to the plain view so we can draw text in pixels, not world coordinates
        window->setView(window->getDefaultView());

        // Title
        sf::Text title(mFont, "PLATFORMER", 72);
        title.setPosition({100.f, 100.f});
        window->draw(title);

        // One line of text per option. The selected one is yellow
        for (int i = 0; i < kNumOptions; ++i) {
            sf::Text text(mFont, mOptions[i], 40);
            text.setPosition({120.f, 300.f + 70.f * i});
            text.setFillColor(i == mSelected ? sf::Color::Yellow : sf::Color::White);
            window->draw(text);
        }
    }
    EntityID mInputEntity; // the entity that owns this scene's InputComponent
    StartGameFunction mStartGame; // called when Start is chosen
    int mSelected; // 0 = Start, 1 = Quit
    sf::Font mFont;
    std::string mOptions[kNumOptions];
};
}
