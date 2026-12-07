#pragma once

#include <string>

#include <SFML/Window/Keyboard.hpp>

#include "InputComponent.h"
#include "SystemManager.h"

namespace ECSEngine {
    // KeyboardSystem: reads the real keyboard and writes it into every InputComponent in the scene
    // It does not move anything. It only answers "which keys are down right now?"
    // while InputSystem (the one that moves the player) then reads that answer

template <typename... Components>
class KeyboardSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static std::string name("KeyboardSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        (void)engine;

        // The window tells us if the player is looking at the game
        // If another app is in front, we treat every key as released.
        bool windowHasFocus = scene->GetWindowManager().GetWindow()->hasFocus();

        auto& entityManager = scene->GetEntityManager();
        auto& inputStorage = entityManager.template GetComponentStorage<InputComponent>();

        for (size_t i = 0; i < inputStorage.mStorage.size(); ++i) {
            // Skip slots whose component was removed
            if (!inputStorage.mValid[i]) {
                continue;
            }
            InputComponent& input = inputStorage.mStorage[i];

            // 1: remember last frame's keys. InputSystem compares "keydown" with "lastKeydown" to find keys
            // that were just pressed (down now, but not down last frame)
            input.lastKeydown = input.keydown;

            // 2: ask SFML about every key and store the answer. Position i in the bitset is the key with scancode number i.
            // (That is why Key::Left, Key::Z, etc. work as bitset positions.)
            for (unsigned int code = 0; code < sf::Keyboard::ScancodeCount; ++code) {
                bool isDown = false;
                if (windowHasFocus) {
                    auto scancode = static_cast<sf::Keyboard::Scancode>(code);
                    isDown = sf::Keyboard::isKeyPressed(scancode);
                }
                input.keydown.set(code, isDown);
            }

            // 3: on this component's very first frame there is no "last frame". Pretend the keys were already down, otherwise a
            // key held while a new scene opens (like Esc to pause) would look like a brand new press and trigger instantly.
            if (!input.initialized) {
                input.lastKeydown = input.keydown;
                input.initialized = true;
            }
        }
        return kContinue;
    }
};
}