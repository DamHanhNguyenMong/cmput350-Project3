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

std::string gResourcePath = "../assets/";
#define COMPONENTS                                                                             \
    ECSEngine::LocationComponent, ECSEngine::MovementComponent, ECSEngine::CollisionComponent, \
        ECSEngine::SpriteComponent, ECSEngine::SpawnComponent, ECSEngine::CameraComponent,     \
        ECSEngine::CameraFollower, ECSEngine::InputComponent, ECSEngine::GravityComponent,     \
        ECSEngine::CameraShake, ECSEngine::ScoreComponent, ECSEngine::RespawnComponent
using Engine = ECSEngine::ECSEngine<COMPONENTS>;
using Scene = ECSEngine::SceneView<COMPONENTS>;

void LoadMap(Scene&, const std::string&, const std::string&) {}

int main(int argc, char* argv[]) {
    if (argc >= 3 && argv[1] == std::string("-path")) {
        gResourcePath = argv[2];
    }
    std::cout << "Usage: " << argv[0] << " [-path resource_path]\n";
    std::cout << "Using resource path: " << gResourcePath << "\n";

    // Engine test code
    Engine engine(1024, 768, "Test Engine");
    // Create the scene (the engine owns the window, the scene shares it)
    auto scene = engine.MakeScene();
    

    // Load sounds
    auto& snd = engine.GetSoundManager();
    snd.RegisterSound(gResourcePath + "sfx_gem.ogg", "star"); // collect a star
    snd.RegisterSound(gResourcePath + "footstep_grass_003.ogg", "land"); // landing
    snd.RegisterSound(gResourcePath + "footstep_snow_001.ogg", "wall"); // pushing on a wall while falling
    snd.RegisterSound(gResourcePath + "sfx_jump.ogg", "jump"); // used later in InputSystem
    snd.RegisterSound(gResourcePath + "laserLarge_000.ogg", "dash");

    // Load maps

    // Place player

    // Setup score component

    // Setup Camera

    // Add all systems
    auto& sm = scene->GetSystemManager();
    sm.AddSystem(std::make_unique<ECSEngine::KeyboardSystem<COMPONENTS>>()); // read keys first
    sm.AddSystem(std::make_unique<ECSEngine::CollisionLateSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::InputSystem<COMPONENTS>>()); // use keys
    sm.AddSystem(std::make_unique<ECSEngine::GravitySystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::MovementSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::CollisionSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::ScoreSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::CameraSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::SpriteSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::SpawnSystem<COMPONENTS>>());

    engine.AddScene(scene); // takes effect at the start of the first frame
    engine.Run(); // runs until the window is closed or a system returns kExit
    return 0;
}
