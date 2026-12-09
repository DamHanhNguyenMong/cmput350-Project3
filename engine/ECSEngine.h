#pragma once

#include <vector>
#include <memory>
#include <utility>
#include <string>
#include <optional>

#include "Scene.h"
#include "SoundManager.h"
#include "WindowManager.h"
#include <SFML/Graphics.hpp>
#include <SFML/Window.hpp>

namespace ECSEngine {

template <typename... Components>
class EngineView {
public:
    virtual ~EngineView() = default;

    virtual SoundManager& GetSoundManager() = 0;
    virtual std::shared_ptr<SceneView<Components...>> GetScene() = 0;
    virtual std::shared_ptr<SceneView<Components...>> MakeScene() = 0;
    virtual void AddScene(std::shared_ptr<SceneView<Components...>> scene) = 0;
    virtual void RemoveScene(int count = 1) = 0; // deferred, applied next frame
};

template <typename... Components>
class ECSEngine : public EngineView<Components...> {
public:
    ECSEngine(unsigned int width, unsigned int height, const std::string& name);
    ~ECSEngine() override = default;

    void Run();

    SoundManager& GetSoundManager() override { return mSoundManager; }

    std::shared_ptr<SceneView<Components...>> GetScene() override {
        return mScenes.empty() ? nullptr : mScenes.back();
    }
    // ECSScene's constructor is private (this class is a friend), and
    // make_shared can't reach private constructors, so use new directly
    std::shared_ptr<SceneView<Components...>> MakeScene() override {
        auto* ptr = new ECSScene<Components...>(mWindowManager);
        return std::shared_ptr<ECSScene<Components...>>(ptr);
    }
    // Deferred: takes effect at the start of the next frame, so a running system can safely add a scene mid-frame
    void AddScene(std::shared_ptr<SceneView<Components...>> scene) override {
        mNewScenes.push_back(std::move(scene));
    }
    void PopScene() {
        if (!mScenes.empty())
            mScenes.pop_back();
    }
    void RemoveScene(int count = 1) override { mPendingPops += count; }


private:
    bool ProcessEvents();
    void MergeNewScenes();
    void ApplyPendingChanges() {
        while (mPendingPops > 0 && !mScenes.empty()) { 
            mScenes.pop_back(); --mPendingPops; 
        }
        mPendingPops = 0;
        MergeNewScenes();
    }
    SoundManager mSoundManager;
    WindowManager mWindowManager; // declared before scenes to outlive them

    std::vector<std::shared_ptr<SceneView<Components...>>> mScenes; // the stack
    std::vector<std::shared_ptr<SceneView<Components...>>> mNewScenes; // waiting queue
    int mPendingPops = 0; // removals requested by systems this frame
    bool running;
};

template <typename... Components>
ECSEngine<Components...>::ECSEngine(unsigned int width, unsigned int height,
                                    const std::string& name)
    : mWindowManager(width, height, name), running(true) {}

template <typename... Components>
void ECSEngine<Components...>::MergeNewScenes() {
    for (auto& scene : mNewScenes)
        mScenes.push_back(std::move(scene)); // move the scene in the waiting queue to the stack
    mNewScenes.clear(); // clear the waiting queue
}

template <typename... Components>
void ECSEngine<Components...>::Run() {
    while (running) {
        // 1. apply queued removals, then queued pushes
        ApplyPendingChanges();
        // 2. no scenes left -> game over
        if (mScenes.empty())
            break;
        // 3. window events (close button)
        if (!ProcessEvents())
            break;

        auto window = mWindowManager.GetWindow();
        window->clear();
        // 4. the TOP scene (last in the vector)
        // Hold a local copy so the scene stays alive for the whole frame, even if a system pops or adds scenes
        auto scene = mScenes.back();
        if (scene->DoOneFrame(this) == kSceneDone) {
            // 5. scene finished -> remove it
            PopScene();
            continue; 
        }

        window->display(); // the engine owns the final display call
    }
}

// Returns false when the window has been closed
template <typename... Components>
bool ECSEngine<Components...>::ProcessEvents() {
    auto window = mWindowManager.GetWindow();
    while (const std::optional<sf::Event> event = window->pollEvent()) {
        if (event->is<sf::Event::Closed>()) {
            window->close();
            running = false;
            return false;
        }
    }
    return true;
}

}  // namespace ECSEngine
