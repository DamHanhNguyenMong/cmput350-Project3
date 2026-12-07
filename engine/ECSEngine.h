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

private:
    bool ProcessEvents();
    void MergeNewScenes();

    SoundManager mSoundManager;
    WindowManager mWindowManager; // declared before scenes to outlive them

    std::vector<std::shared_ptr<SceneView<Components...>>> mScenes;
    std::vector<std::shared_ptr<SceneView<Components...>>> mNewScenes;

    bool running;
};

template <typename... Components>
ECSEngine<Components...>::ECSEngine(unsigned int width, unsigned int height,
                                    const std::string& name)
    : mWindowManager(width, height, name), running(true) {}

template <typename... Components>
void ECSEngine<Components...>::MergeNewScenes() {
    for (auto& scene : mNewScenes)
        mScenes.push_back(std::move(scene));
    mNewScenes.clear();
}

template <typename... Components>
void ECSEngine<Components...>::Run() {
    while (running) {
        MergeNewScenes();
        if (mScenes.empty())
            break;

        if (!ProcessEvents())
            break;

        auto window = mWindowManager.GetWindow();
        window->clear();

        // Hold a local copy so the scene stays alive for the whole frame, even if a system pops or adds scenes.
        auto scene = mScenes.back();
        if (scene->DoOneFrame(this) == kSceneDone)
            PopScene();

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
