#include <fstream>
#include <iostream>

#include "CameraSystem.h"
#include "CollisionComponent.h"
#include "CollisionLateSystem.h"
#include "CollisionSystem.h"
#include "ECSEngine.h"
#include "EntityManager.h"
#include "GravitySystem.h"
#include "InputComponent.h"
#include "InputSystem.h"
#include "LocationComponent.h"
#include "MathUtil.h"
#include "MovementSystem.h"
#include "ScoreComponent.h"
#include "ScoreSystem.h"
#include "SpawnComponent.h"
#include "SpawnSystem.h"
#include "SpriteComponent.h"
#include "SpriteManager.h"
#include "SpriteSystem.h"
#include "KeyboardSystem.h"
#include "MenuSystem.h"

std::string gResourcePath = "../assets/";

#define COMPONENTS                                                                             \
    ECSEngine::LocationComponent, ECSEngine::MovementComponent, ECSEngine::CollisionComponent, \
        ECSEngine::SpriteComponent, ECSEngine::SpawnComponent, ECSEngine::CameraComponent,     \
        ECSEngine::CameraFollower, ECSEngine::InputComponent, ECSEngine::GravityComponent,     \
        ECSEngine::CameraShake, ECSEngine::ScoreComponent, ECSEngine::RespawnComponent

using Engine = ECSEngine::ECSEngine<COMPONENTS>;
using EView = ECSEngine::EngineView<COMPONENTS>;
using SView = ECSEngine::SceneView<COMPONENTS>;
using ECSEngine::EntityID;
using ECSEngine::InputComponent;
using ECSEngine::kContinue;
using ECSEngine::kExit;
using ECSEngine::Point2D;
using ECSEngine::Rect;
using ECSEngine::tSystemReturn;

// Placeholder gameplay: draws a green box and ends when Esc is pressed.
// Later this is replaced by the real gameplay systems.
class EscapeSystem : public ECSEngine::System<COMPONENTS> {
public:
    explicit EscapeSystem(EntityID inputEntity) : mInputEntity(inputEntity) {}

    tSystemReturn Run(EView*, SView* scene) override {
        auto& input = scene->GetEntityManager().GetComponent<InputComponent>(mInputEntity);

        // Esc pressed this frame? (down now, not down last frame)
        size_t esc = static_cast<size_t>(sf::Keyboard::Scan::Escape);
        if (input.keydown.test(esc) && !input.lastKeydown.test(esc)) {
            return kExit;  // finish this scene, the engine pops it, the menu resumes
        }

        scene->GetWindowManager().DebugDrawRect(Rect{Point2D(100, 100), 200.f, 200.f}, 0, 255, 0);
        return kContinue;
    }

    const std::string& GetName() const override {
        static std::string name("EscapeSystem");
        return name;
    }

private:
    EntityID mInputEntity;
};

// Called by the menu when Start is chosen: build a gameplay scene and queue it.
void StartGameplay(EView* engine) {
    auto scene = engine->MakeScene();

    // Every scene that reads the keyboard needs an entity with an InputComponent
    auto& em = scene->GetEntityManager();
    EntityID player = em.CreateEntity("player");
    em.AddComponent(player, InputComponent{player});

    // Order matters: read the keyboard first, then use it
    auto& sm = scene->GetSystemManager();
    sm.AddSystem(std::make_unique<ECSEngine::KeyboardSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<EscapeSystem>(player));

    engine->AddScene(scene);  // starts next frame, on top of the menu
}

int main(int argc, char* argv[]) {
    if (argc >= 3 && argv[1] == std::string("-path")) {
        gResourcePath = argv[2];
    }

    Engine engine(1024, 768, "Platformer");

    // Build the menu scene
    auto menu = engine.MakeScene();
    menu->GetWindowManager().GetWindow()->setFramerateLimit(60);

    auto& em = menu->GetEntityManager();
    EntityID menuInput = em.CreateEntity("menuInput");
    em.AddComponent(menuInput, InputComponent{menuInput});

    auto& sm = menu->GetSystemManager();
    sm.AddSystem(std::make_unique<ECSEngine::KeyboardSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::MenuSystem<COMPONENTS>>(
        menuInput, gResourcePath + "font.ttf", &StartGameplay));

    engine.AddScene(menu);
    engine.Run();
    return 0;
}
