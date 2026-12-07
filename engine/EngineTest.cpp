#include <cassert>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "ECSEngine.h"
#include "EntityManager.h"
#include "InputComponent.h"

using ECSEngine::EntityManager;
using ECSEngine::EntityID;
using ECSEngine::EngineView;
using ECSEngine::SceneView;
using ECSEngine::System;
using ECSEngine::tSystemReturn;
using ECSEngine::kExit;
using ECSEngine::kContinue;
using ECSEngine::Rect;
using ECSEngine::Point2D;
using ECSEngine::InputComponent;

struct Position { float x, y; };
struct Health { int hp; };
struct Name { std::string s; };

using Mgr = EntityManager<Position, Health, Name>;

static void TestEntityManager() {
    // Sequential IDs, no components at start
    {
        Mgr m;
        auto a = m.CreateEntity("a");
        auto b = m.CreateEntity("b");
        assert(a == 0 && b == 1);
        assert(m.IsValid(a) && m.IsValid(b));
        assert(!m.HasComponent<Position>(a));
        assert(m.EntityCount() == 2);
    }
    // Add / Get / Has / modify
    {
        Mgr m;
        auto e = m.CreateEntity("e");
        m.AddComponent(e, Position{1, 2});
        assert(m.HasComponent<Position>(e));
        assert(m.GetComponent<Position>(e).x == 1);
        m.GetComponent<Position>(e).x = 5;
        assert(m.GetComponent<Position>(e).x == 5);
        assert(!m.HasComponent<Health>(e));
    }
    // Components are per-entity (no mixing)
    {
        Mgr m;
        auto a = m.CreateEntity("a");
        auto b = m.CreateEntity("b");
        m.AddComponent(a, Health{10});
        m.AddComponent(b, Health{20});
        assert(m.GetComponent<Health>(a).hp == 10);
        assert(m.GetComponent<Health>(b).hp == 20);
    }
    // RemoveComponent and slot reuse
    {
        Mgr m;
        auto a = m.CreateEntity("a");
        auto b = m.CreateEntity("b");
        m.AddComponent(a, Health{10});
        m.RemoveComponent<Health>(a);
        assert(!m.HasComponent<Health>(a));
        assert(m.GetComponentStorage<Health>().mFreeList.size() == 1);
        m.AddComponent(b, Health{20});  // reuses a's slot
        auto& st = m.GetComponentStorage<Health>();
        assert(st.mStorage.size() == 1);
        assert(st.mFreeList.empty());
        assert(m.GetComponent<Health>(b).hp == 20);
    }
    // RemoveEntity frees components, ID is reused, no stale components
    {
        Mgr m;
        auto a = m.CreateEntity("a");
        m.AddComponent(a, Position{1, 1});
        m.AddComponent(a, Health{1});
        m.RemoveEntity(a);
        assert(!m.IsValid(a));
        assert(m.EntityCount() == 0);
        assert(m.GetComponentStorage<Position>().mFreeList.size() == 1);
        assert(m.GetComponentStorage<Health>().mFreeList.size() == 1);
        auto c = m.CreateEntity("c");
        assert(c == a);
        assert(m.IsValid(c));
        assert(!m.HasComponent<Position>(c));
        assert(!m.HasComponent<Health>(c));
    }
    // Iteration with manual skipping of gaps
    {
        Mgr m;
        auto e0 = m.CreateEntity("0");
        auto e1 = m.CreateEntity("1");
        auto e2 = m.CreateEntity("2");
        auto e3 = m.CreateEntity("3");
        m.RemoveEntity(e1);
        m.RemoveEntity(e2);

        std::vector<EntityID> seen;
        for (auto it = m.cbegin(); it != m.cend(); ++it) {
            if (!m.IsValid(it->GetID())) continue;
            seen.push_back(it->GetID());
        }
        assert((seen == std::vector<EntityID>{e0, e3}));

        // Raw iteration still visits every slot
        size_t total = 0;
        for (auto it = m.cbegin(); it != m.cend(); ++it) ++total;
        assert(total == 4);
    }
    // Gaps at the start and the end
    {
        Mgr m;
        auto e0 = m.CreateEntity("0");
        auto e1 = m.CreateEntity("1");
        auto e2 = m.CreateEntity("2");
        m.RemoveEntity(e0);
        m.RemoveEntity(e2);
        size_t valid = 0;
        for (auto it = m.cbegin(); it != m.cend(); ++it)
            if (m.IsValid(it->GetID())) { assert(it->GetID() == e1); ++valid; }
        assert(valid == 1);
    }
    // Empty manager and all removed
    {
        Mgr m;
        assert(m.cbegin() == m.cend());
        auto a = m.CreateEntity("a");
        auto b = m.CreateEntity("b");
        m.RemoveEntity(a);
        m.RemoveEntity(b);
        assert(m.EntityCount() == 0);
        for (auto it = m.cbegin(); it != m.cend(); ++it)
            assert(!m.IsValid(it->GetID()));
    }
    // Non-trivial component + const access
    {
        Mgr m;
        auto e = m.CreateEntity("e");
        m.AddComponent(e, Name{"hello"});
        const Mgr& cm = m;
        assert(cm.HasComponent<Name>(e));
        assert(cm.GetComponentStorage<Name>().mStorage.size() == 1);
        assert(m.GetComponent<Name>(e).s == "hello");
    }
    // Stress: create/remove cycles must not grow storage
    {
        Mgr m;
        for (int round = 0; round < 100; ++round) {
            std::vector<EntityID> ids;
            for (int i = 0; i < 100; ++i) {
                auto id = m.CreateEntity("x");
                m.AddComponent(id, Position{float(i), 0});
                ids.push_back(id);
            }
            for (auto id : ids) m.RemoveEntity(id);
            assert(m.EntityCount() == 0);
        }
        assert(m.GetComponentStorage<Position>().mStorage.size() == 100);
    }
    std::cout << "EntityManager tests passed\n";
}

// Part 3: engine + scene tests (these open a window)

using Engine = ECSEngine::ECSEngine<InputComponent>;
using EView = EngineView<InputComponent>;
using SView = SceneView<InputComponent>;

// Input used to be polled inside the engine. It is now a system, so it
// lives in the scene. This one refreshes the InputComponent each frame.
// NOTE: assumes InputComponent::keydown / lastKeydown are std::bitset
// indexed by sf::Keyboard::Scancode. Adjust if yours differs.
class InputSystem : public System<InputComponent> {
public:
    explicit InputSystem(EntityID player) : mPlayer(player) {}

    tSystemReturn Run(EView*, SView* scene) override {
        auto& in = scene->GetEntityManager().GetComponent<InputComponent>(mPlayer);
        in.lastKeydown = in.keydown;
        for (unsigned int i = 0; i < sf::Keyboard::ScancodeCount; ++i) {
            auto code = static_cast<sf::Keyboard::Scancode>(i);
            in.keydown.set(i, sf::Keyboard::isKeyPressed(code));
        }
        return kContinue;
    }
    const std::string& GetName() const override { return mName; }

private:
    EntityID mPlayer;
    std::string mName = "InputSystem";
};

class TestSystem : public System<InputComponent> {
public:
    explicit TestSystem(EntityID player) : mPlayer(player) {}

    tSystemReturn Run(EView* engine, SView* scene) override {
        assert(engine != nullptr && scene != nullptr);
        // The engine should hand back the scene that is currently running
        assert(engine->GetScene().get() == scene);

        auto& in = scene->GetEntityManager().GetComponent<InputComponent>(mPlayer);

        if (in.keydown != in.lastKeydown)
            std::cout << "frame " << mFrames << ": keys changed\n";

        if (in.keydown.test(static_cast<size_t>(sf::Keyboard::Scan::Escape)))
            return kExit;

        scene->GetWindowManager().DebugDrawRect(
            Rect{Point2D(100, 100), 50.f, 50.f}, 255, 0, 0);

        return ++mFrames >= 1800 ? kExit : kContinue;  // ~30 s at 60 fps
    }
    const std::string& GetName() const override { return mName; }

private:
    EntityID mPlayer;
    int mFrames = 0;
    std::string mName = "TestSystem";
};

static void TestEngine() {
    Engine engine(800, 600, "Scene test");

    auto scene = engine.MakeScene();
    auto& em = scene->GetEntityManager();
    auto player = em.CreateEntity("player");
    em.AddComponent(player, InputComponent{player});

    scene->GetSystemManager().AddSystem(std::make_unique<InputSystem>(player));
    scene->GetSystemManager().AddSystem(std::make_unique<TestSystem>(player));

    engine.AddScene(scene);
    engine.Run();
    std::cout << "Engine exited cleanly (Esc, window close, or 30 s)\n";
}

// Scene stack: the top scene runs until done, is popped, then the one
// beneath it resumes. Logs which scene ran each frame.
class CountSystem : public System<InputComponent> {
public:
    CountSystem(std::string name, int limit, std::vector<std::string>& log)
        : mName(std::move(name)), mLimit(limit), mLog(log) {}

    tSystemReturn Run(EView*, SView*) override {
        mLog.push_back(mName);
        return ++mFrames >= mLimit ? kExit : kContinue;
    }
    const std::string& GetName() const override { return mName; }

private:
    std::string mName;
    int mLimit;
    int mFrames = 0;
    std::vector<std::string>& mLog;
};

static void TestSceneStack() {
    Engine engine(400, 300, "Scene stack test");
    std::vector<std::string> log;

    auto bottom = engine.MakeScene();
    bottom->GetSystemManager().AddSystem(std::make_unique<CountSystem>("A", 2, log));
    auto top = engine.MakeScene();
    top->GetSystemManager().AddSystem(std::make_unique<CountSystem>("B", 3, log));

    engine.AddScene(bottom);
    engine.AddScene(top);  // added last, so it runs first
    engine.Run();

    assert((log == std::vector<std::string>{"B", "B", "B", "A", "A"}));
    std::cout << "Scene stack test passed\n";
}

int main(int argc, char* argv[]) {
    TestEntityManager();
    if (argc > 1 && std::string(argv[1]) == "--headless") return 0;  // skip window tests
    TestSceneStack();
    TestEngine();
    return 0;
}