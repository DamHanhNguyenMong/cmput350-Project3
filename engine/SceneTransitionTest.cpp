// Three-scene transition test
//
// Expected stack behaviour:
// Menu pushes Gameplay -> Gameplay runs (Menu frozen underneath)
// Gameplay pushes Pause -> Pause runs (Gameplay frozen underneath)
// Pause finishes -> Gameplay resumes, then finishes
// Gameplay finished -> Menu resumes, then finishes
// Stack empty -> engine.Run() returns

#include <cassert>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "ECSEngine.h"
#include "EntityManager.h"
#include "InputComponent.h"

using ECSEngine::EngineView;
using ECSEngine::SceneView;
using ECSEngine::System;
using ECSEngine::tSystemReturn;
using ECSEngine::kExit;
using ECSEngine::kContinue;
using ECSEngine::Rect;
using ECSEngine::Point2D;
using ECSEngine::InputComponent;

using Engine = ECSEngine::ECSEngine<InputComponent>;
using EView = EngineView<InputComponent>;
using SView = SceneView<InputComponent>;

enum SceneKind { kMenu, kGameplay, kPause };

// Every event is printed and also recorded so main() can check the order
std::vector<std::string> gLog;

void Log(const std::string& msg) {
    std::cout << msg << "\n";
    gLog.push_back(msg);
}

std::string KindName(SceneKind kind) {
    if (kind == kMenu) return "Menu";
    if (kind == kGameplay) return "Gameplay";
    return "Pause";
}

// Makes a new scene of the given kind and queues it on the engine
void PushScene(EView* engine, SceneKind kind);

// One system per scene. It:
// 1. logs when the scene first runs
// 2. waits a number of frames
// 3. either pushes another scene (and stays on the stack)
//    or finishes by returning kExit
// 4. if it runs again after pushing, the scene on top has finished,
//    so it logs "resumed" and finishes too
class TransitionSystem : public System<InputComponent> {
public:
    TransitionSystem(SceneKind self, int waitFrames, bool hasNext, SceneKind next)
        : mSelf(self), mWait(waitFrames), mHasNext(hasNext), mNext(next),
          mName(KindName(self) + "System") {}

    tSystemReturn Run(EView* engine, SView* scene) override {
        // The engine should report this scene as the one currently running
        assert(engine->GetScene().get() == scene);
        std::string who = KindName(mSelf);

        if (mPushed) {
            Log(who + ": resumed, finishing");
            return kExit;
        }

        if (!mStarted) {
            Log(who + ": started");
            mStarted = true;
        }

        // Each scene draws its own colour so you can see which one is on top
        DrawBox(scene);

        ++mFrames;
        if (mFrames < mWait)
            return kContinue;

        if (mHasNext) {
            Log(who + ": pushing " + KindName(mNext));
            PushScene(engine, mNext);
            mPushed = true;
            return kContinue;
        }

        Log(who + ": finishing");
        return kExit;
    }

    const std::string& GetName() const override { return mName; }

private:
    void DrawBox(SView* scene) {
        Rect box{Point2D(100, 100), 200.f, 200.f};
        if (mSelf == kMenu)
            scene->GetWindowManager().DebugDrawRect(box, 0, 0, 255); // blue
        else if (mSelf == kGameplay)
            scene->GetWindowManager().DebugDrawRect(box, 0, 255, 0); // green
        else
            scene->GetWindowManager().DebugDrawRect(box, 255, 0, 0); // red
    }

    SceneKind mSelf;
    int mWait;
    bool mHasNext;
    SceneKind mNext;
    std::string mName;
    int mFrames = 0;
    bool mStarted = false;
    bool mPushed = false;
};

void PushScene(EView* engine, SceneKind kind) {
    auto scene = engine->MakeScene();
    scene->GetWindowManager().GetWindow()->setFramerateLimit(60);

    const int kWait = 60;  // about 1 second per scene

    if (kind == kMenu) {
        scene->GetSystemManager().AddSystem(std::make_unique<TransitionSystem>(kMenu, kWait, true, kGameplay));
    } else if (kind == kGameplay) {
        scene->GetSystemManager().AddSystem(std::make_unique<TransitionSystem>(kGameplay, kWait, true, kPause));
    } else {
        scene->GetSystemManager().AddSystem(std::make_unique<TransitionSystem>(kPause, kWait, false, kMenu));
    }

    engine->AddScene(scene);
}

int main() {
    Engine engine(800, 600, "Scene transition test");

    PushScene(&engine, kMenu);
    engine.Run();

    std::vector<std::string> expected = {
        "Menu: started",
        "Menu: pushing Gameplay",
        "Gameplay: started",
        "Gameplay: pushing Pause",
        "Pause: started",
        "Pause: finishing",
        "Gameplay: resumed, finishing",
        "Menu: resumed, finishing",
    };

    if (gLog == expected) {
        std::cout << "Scene transition test passed\n";
        return 0;
    }

    // Window closed early, or the order was wrong
    std::cout << "Scene transition test did NOT complete as expected\n";
    return 1;
}