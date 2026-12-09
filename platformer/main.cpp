#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>

#include "CameraComponent.h"
#include "CameraFollowerComponent.h"
#include "CameraShakeComponent.h"
#include "CameraSystem.h"
#include "CollisionComponent.h"
#include "CollisionLateSystem.h"
#include "CollisionSystem.h"
#include "ECSEngine.h"
#include "EntityManager.h"
#include "GravityComponent.h"
#include "GravitySystem.h"
#include "InputComponent.h"
#include "InputSystem.h"
#include "KeyboardSystem.h"
#include "LocationComponent.h"
#include "MapLoader.h"
#include "MathUtil.h"
#include "MenuSystem.h"
#include "MovementComponent.h"
#include "MovementSystem.h"
#include "ParticleManager.h"
#include "PauseSystem.h"
#include "RespawnComponent.h"
#include "ScoreComponent.h"
#include "ScoreSystem.h"
#include "SpawnComponent.h"
#include "SpawnSystem.h"
#include "SpriteComponent.h"
#include "SpriteManager.h"
#include "SpriteSystem.h"
#include "FinishSystem.h"

std::string gResourcePath = "../assets/";
#define COMPONENTS                                                                             \
    ECSEngine::LocationComponent, ECSEngine::MovementComponent, ECSEngine::CollisionComponent, \
        ECSEngine::SpriteComponent, ECSEngine::SpawnComponent, ECSEngine::CameraComponent,     \
        ECSEngine::CameraFollower, ECSEngine::InputComponent, ECSEngine::GravityComponent,     \
        ECSEngine::CameraShake, ECSEngine::ScoreComponent, ECSEngine::RespawnComponent
        
using Engine = ECSEngine::ECSEngine<COMPONENTS>;
using EView = ECSEngine::EngineView<COMPONENTS>;
using SView = ECSEngine::SceneView<COMPONENTS>;
using ECSEngine::CameraComponent;
using ECSEngine::CameraFollower;
using ECSEngine::CameraShake;
using ECSEngine::CollisionComponent;
using ECSEngine::EntityID;
using ECSEngine::GravityComponent;
using ECSEngine::InputComponent;
using ECSEngine::kContinue;
using ECSEngine::LocationComponent;
using ECSEngine::MovementComponent;
using ECSEngine::Point2D;
using ECSEngine::Rect;
using ECSEngine::RespawnComponent;
using ECSEngine::ScoreComponent;
using ECSEngine::SpriteComponent;
using ECSEngine::tSystemReturn;

class DebugDrawSystem : public ECSEngine::System<COMPONENTS> {
public:
    tSystemReturn Run(EView*, SView* scene) override {
        auto& em = scene->GetEntityManager();
        for (auto it = em.cbegin(); it != em.cend(); ++it) {
            EntityID id = it->GetID();
            if (!em.IsValid(id)) continue;
            if (!em.HasComponent<LocationComponent>(id)) continue;
            if (!em.HasComponent<CollisionComponent>(id)) continue;

            auto& location = em.GetComponent<LocationComponent>(id);
            auto& collision = em.GetComponent<CollisionComponent>(id);
            Rect box = ECSEngine::WorldBox(collision.collisionBox, location.loc);

            if (collision.staticEntity) {
                scene->GetWindowManager().DebugDrawRect(box, 150, 150, 150);
            } else {
                scene->GetWindowManager().DebugDrawRect(box, 255, 60, 60);
            }
        }
        return kContinue;
    }
    const std::string& GetName() const override {
        static std::string name("DebugDrawSystem");
        return name;
    }
};

EntityID AddPlayer(SView* scene, const Point2D& start) {
    auto& em = scene->GetEntityManager();
    auto& spm = scene->GetSpriteManager();
    auto& shm = scene->GetShaderManager();
    shm.RegisterShader(gResourcePath + "shaders/collect.frag", "collect");

    EntityID id = em.CreateEntity("Player");
    em.AddComponent(id, LocationComponent{start});
    em.AddComponent(id, MovementComponent{});
    em.AddComponent(id, GravityComponent(Point2D(0.0f, 1.5f)));
    em.AddComponent(id, InputComponent(id));
    em.AddComponent(id, RespawnComponent{start});

    // Sprite: one 128x128 frame from the characters sheet
    SpriteComponent sprite{};
    sprite.textureID = spm.RegisterTexture(gResourcePath + "squirrel/Idle.png",
                                           Rect{{0, 0}, 192, 192});
    // Load Animations
    sprite.animationFrames.push_back(sprite.textureID);
    sprite.animationFrames.push_back(spm.RegisterTexture(gResourcePath + "squirrel/WalkRun.png", 
                                    Rect{{0, 0}, 192, 192}));  // Frame 2
    sprite.animationFrames.push_back(spm.RegisterTexture(gResourcePath + "squirrel/WalkRun.png",
                                    Rect{{192, 0}, 192, 192}));
    sprite.animationFrames.push_back(spm.RegisterTexture(gResourcePath + "squirrel/WalkRun.png",
                                    Rect{{384, 0}, 192, 192}));
    sprite.animationFrames.push_back(spm.RegisterTexture(gResourcePath + "squirrel/WalkRun.png",
                                    Rect{{576, 0}, 192, 192}));
    sprite.bounds = Rect{{-32, -52}, 192, 192};
    sprite.worldSpace = true;
    sprite.animated = true;

    sf::Shader* playerShader = shm.GetShader("collect");  // purple glow shader
    playerShader->setUniform("texture", sf::Shader::CurrentTexture);
    playerShader->setUniform("glow", 0.0f);
    sprite.shader = playerShader;

    em.AddComponent(id, sprite);

    // Collision box: slimmer than the sprite so it fits between the walls
    CollisionComponent collision{};
    collision.collisionBox = Rect{{32, 20}, 64, 72};
    collision.previousLocation = start;
    em.AddComponent(id, collision);
    return id;
}

void AddBonusStar(SView* scene) {
    auto& em = scene->GetEntityManager();
    auto& spm = scene->GetSpriteManager();

    Point2D loc(8 * 64.0f, 6 * 64.0f);  // column 8, row 6
    EntityID id = em.CreateEntity("Star");
    em.AddComponent(id, LocationComponent{loc});
    em.AddComponent(id, MovementComponent{});  // zero velocity, no gravity: floats in place

    SpriteComponent sprite{};
    sprite.textureID = spm.RegisterTexture(gResourcePath + "ACORN.png", Rect{{0, 0}, 64, 64});
                                           
    sprite.bounds = Rect{{0, 0}, 64, 64};
    sprite.worldSpace = true;
    em.AddComponent(id, sprite);

    CollisionComponent collision{};
    collision.collisionBox = Rect{{0, 0}, 64, 64};
    collision.previousLocation = loc;
    em.AddComponent(id, collision);
}

EntityID AddScore(SView* scene) {
    auto& em = scene->GetEntityManager();
    auto& spm = scene->GetSpriteManager();

    ScoreComponent score{};
    score.score = 0;

    // A texture for each digit 0-9 (stacked in one column of the tile sheet)
    const float digitSide = 64.0f;
    float x = 13 * digitSide;
    for (int digit = 0; digit < 10; digit++) {
        float y = (13 - digit) * digitSide;
        score.digitTextureID[digit] = spm.RegisterTexture(
            gResourcePath + "spritesheet-tiles-default.png", Rect{{x, y}, digitSide, digitSide});
    }

    // Three digit entities (hundreds, tens, ones), fixed on the screen
    const float scoreX = 20.0f;
    const float scoreY = 20.0f;
    for (int i = 0; i < 3; i++) {
        EntityID digitId = em.CreateEntity("ScoreDigit" + std::to_string(i));

        LocationComponent location;
        location.loc = Point2D(scoreX + (i * digitSide), scoreY);
        em.AddComponent(digitId, location);

        SpriteComponent sprite{};
        sprite.textureID = score.digitTextureID[0];
        sprite.bounds = Rect{{0.0f, 0.0f}, digitSide, digitSide};
        sprite.worldSpace = false;  // false = drawn in screen space, ignores the camera
        em.AddComponent(digitId, sprite);

        score.digitID[i] = digitId;
    }

    EntityID scoreID = em.CreateEntity("Score");
    em.AddComponent(scoreID, score);
    return scoreID;
}

void AddCamera(SView* scene, EntityID player, const Point2D& playerStart) {
    auto& em = scene->GetEntityManager();

    Rect windowRect = scene->GetWindowManager().GetWindowBounds();
    float width = windowRect.width;
    float height = windowRect.height;

    CameraComponent camera{};
    camera.position = {playerStart.x, height / 2.0f};
    camera.worldUnitsPerPixel = 1.0f;
    camera.hardExclusion = Rect{{width * 0.2f, 0.0f}, width * 0.5f, height};  // 0.2W to 0.7W
    camera.softExclusion = Rect{{width * 0.3f, 0.0f}, width * 0.2f, height};  // 0.3W to 0.5W
    camera.speed = 0.1f;

    EntityID cameraID = em.CreateEntity("Camera");
    em.AddComponent(cameraID, camera);
    em.AddComponent(cameraID, CameraFollower{player});
    em.AddComponent(cameraID, CameraShake{0, {0.0f, 0.0f}});
}

// Total stars the player can collect = sum of every spawner's totalSpawns
// Call it right after loading the maps, before the first frame runs
int CountStarsToCollect(SView* scene) {
    auto& em = scene->GetEntityManager();
    int total = 0;
    for (auto it = em.cbegin(); it != em.cend(); ++it) {
        EntityID id = it->GetID();
        if (!em.IsValid(id)) continue;
        if (em.HasComponent<ECSEngine::SpawnComponent>(id)) {
            total += em.GetComponent<ECSEngine::SpawnComponent>(id).totalSpawns;
        }
    }
    return total;
}

void StartGameplay(EView* engine) {
    auto scene = engine->MakeScene();
    SView* s = scene.get();
    auto& shm = scene->GetShaderManager();
    shm.RegisterShader(gResourcePath + "shaders/door.frag", "door");

    // 1: the world (throws "Cant open map:..." if the path is wrong)
    ECSEngine::LoadMap(*s, gResourcePath, "newsky.map", 200);
    ECSEngine::LoadMap(*s, gResourcePath, "mainMap.map");
    ECSEngine::LoadMap(*s, gResourcePath, "doors.map");

    // everything else that lives in the world
    int starsRequired = CountStarsToCollect(s); // count BEFORE adding other things
    Point2D playerStart(800.0f, 560.0f);
    EntityID player = AddPlayer(s, playerStart);
    EntityID scoreID = AddScore(s);
    //AddBonusStar(s);
    AddScore(s);
    AddCamera(s, player, playerStart);
    float goalX = 84 * 64.0f; // the blue door's column
    Rect goal{{goalX, -1000.f}, 64.f, 4000.f};
    // They run in exactly this order every frame
    auto& sm = scene->GetSystemManager();
    sm.AddSystem(std::make_unique<ECSEngine::KeyboardSystem<COMPONENTS>>()); // read keys
    sm.AddSystem(std::make_unique<ECSEngine::CollisionLateSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::InputSystem<COMPONENTS>>()); // keys -> velocity
    sm.AddSystem(std::make_unique<ECSEngine::GravitySystem<COMPONENTS>>()); // gravity -> velocity
    sm.AddSystem(std::make_unique<ECSEngine::MovementSystem<COMPONENTS>>()); // velocity -> location
    sm.AddSystem(std::make_unique<ECSEngine::CollisionSystem<COMPONENTS>>()); // push out of walls
    sm.AddSystem(std::make_unique<ECSEngine::ScoreSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::CameraSystem<COMPONENTS>>()); // move the view
    sm.AddSystem(std::make_unique<ECSEngine::SpriteSystem<COMPONENTS>>()); // teammate's drawing
    sm.AddSystem(std::make_unique<ECSEngine::SpawnSystem<COMPONENTS>>());
    //sm.AddSystem(std::make_unique<DebugDrawSystem>()); // DELETE later
    sm.AddSystem(std::make_unique<ECSEngine::SpawnSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::WinTriggerSystem<COMPONENTS>>( player, scoreID, goal, starsRequired, gResourcePath));
    // Pause trigger is ALWAYS last, so the pause snapshot sees a fully drawn frame
    sm.AddSystem(std::make_unique<ECSEngine::PauseTriggerSystem<COMPONENTS>>(player, gResourcePath));

    auto& pm = scene->GetParticleManager();
    auto& spm = scene->GetSpriteManager();
    pm.textureID = spm.RegisterTexture(gResourcePath + "dot.png", Rect{{0, 0}, 8, 8});

    engine->AddScene(scene);  // starts next frame, on top of the menu
}

int main(int argc, char* argv[]) {
    if (argc >= 3 && argv[1] == std::string("-path")) {
        gResourcePath = argv[2];
    }
    std::cout << "Usage: " << argv[0] << " [-path resource_path]\n";
    std::cout << "Using resource path: " << gResourcePath << "\n";

    Engine engine(1024, 768, "Platformer");

    // Sounds live on the ENGINE and are registered ONCE here.
    // (Registering twice throws, so never do this inside StartGameplay.)
    auto& snd = engine.GetSoundManager();
    snd.RegisterSound(gResourcePath + "sfx_gem.ogg", "star");
    snd.RegisterSound(gResourcePath + "footstep_grass_003.ogg", "land");
    snd.RegisterSound(gResourcePath + "footstep_snow_001.ogg", "wall");
    snd.RegisterSound(gResourcePath + "sfx_jump.ogg", "jump");
    snd.RegisterSound(gResourcePath + "laserLarge_000.ogg", "dash");

    // Menu scene: the first scene on the stack
    auto menu = engine.MakeScene();
    menu->GetWindowManager().GetWindow()->setFramerateLimit(60); // physics is per frame

    auto& em = menu->GetEntityManager();
    EntityID menuInput = em.CreateEntity("menuInput");
    em.AddComponent(menuInput, InputComponent{menuInput});

    auto& sm = menu->GetSystemManager();
    sm.AddSystem(std::make_unique<ECSEngine::KeyboardSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::MenuSystem<COMPONENTS>>(menuInput, gResourcePath, &StartGameplay)); 

    engine.AddScene(menu);
    engine.Run();
    return 0;
}