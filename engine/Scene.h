#pragma once

#include "EntityManager.h"
#include "WindowManager.h"
#include "SystemManager.h"

namespace ECSEngine {

template <typename... Components> 
class EngineView;
template <typename... Components> 
class ECSEngine;

enum tSceneReturn {
	kSceneContinue, kSceneDone
};

template <typename... Components>
class SceneView {
public:
    virtual ~SceneView() = default;
    virtual EntityManager<Components...>& GetEntityManager() = 0;
    virtual WindowManager& GetWindowManager() = 0;
    virtual SystemManager<Components...>& GetSystemManager() = 0;

    virtual tSceneReturn DoOneFrame(EngineView<Components...>* engine) = 0;
};

template <typename... Components>
class ECSScene : public SceneView<Components...>
{
public:
	EntityManager<Components...> &GetEntityManager() override
	{
		return mEntityManager;
	}
	WindowManager &GetWindowManager() override
	{
		return mWindowManager;
	}
	SystemManager<Components...> &GetSystemManager() override
	{
		return mSystemManager;
	}
	[[nodiscard]] tSceneReturn DoOneFrame(EngineView<Components...>* engine) override {
        if (!mSystemManager.Run(engine, this))
            return kSceneDone;

        return kSceneContinue;
    }
private:
	friend class ECSEngine<Components...>;
    explicit ECSScene(WindowManager& windowManager)
        : mWindowManager(windowManager) {}

    WindowManager& mWindowManager;
    EntityManager<Components...> mEntityManager;
    SystemManager<Components...> mSystemManager;
};


}