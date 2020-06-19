// nothing other than Application.cpp actually needs to include this
// it just feels cleaner to have the class definition in a header

#include "stdafx.h"
#include "System/Application.h"
#include "DemoApplication/AppResourcesWrapper.h"
#include "DemoApplication/DefaultGlobalLights.h"
#include "DemoApplication/DummyTweakClass.h"
#include "DemoApplication/PlaceholderCullableObjects.h"

#include "Renderer/View/ReflectionView.h"
#include "RenderAPI/DeviceTimer.h"
#include "Maths/Smooth.h"
#include "Tweak/Tweak.h"

class Device;
class Camera;
class View;
class Scene;
class PassChain;
class SceneRendererPass;
class DebugPass;
class DeviceInitable;
class TweakWindow;
class ReflectionView;
class LandscapeSceneObject;

// seems a bit mad not defining this in a header, but it does make adding classes to this file a lot simpler
class RenderApplication : public Application
{
public:
    RenderApplication() {}

    std::vector<ApplicationOption>& GetOptions() override { return m_applicationOptions; }
    void GatherSamples(std::vector<std::string>& samples) override {}
    void SetArguments(const std::vector<std::string>& arguments) override {}

    bool Init(const ApplicationInitData& initData, const size_t initDataSize, std::vector<std::string>& models) override;
    void PreTick() override;
    bool Tick(const ApplicationTickData& tickData) override;
    void Done() override;

private:
    void InitScene(const ApplicationInitData& initData);
    void DoneScene();
    void SetDeferredLightsOnViewLighting(ViewLighting& viewLighting, const glm::vec3& sceneCentre, float sceneRadius, const float dt);

    std::vector<ApplicationOption> m_applicationOptions;

    byte* m_initData;
    size_t m_initDataSize;

    // all of this has scene scope i think
    // possibly we could even create a class to hold it to clarify this
    AppResourcesWrapper m_resourcesWrapper;
    Device* m_device;
    Camera* m_camera;
    View* m_mainView;

    // TERRAIN_TEST
    ReflectionView* m_reflectionView;
    SceneRendererPass* m_reflectionSceneRenderPass;
    LandscapeSceneObject* m_landscapeSceneObject;
    PlaceholderCullableObjects* m_cullables;

    Smooth<32> m_dtSmoother;

    DefaultGlobalLights* m_defaultGlobalLights;
    DummyTweakClass* m_dummy;

    PassChain* m_passChain;
    SceneRendererPass* m_mainSceneRenderPass;
    DebugPass* m_debugPostProcess;
    Scene* m_scene;

    glm::vec3 m_sceneCentre;
    float m_sceneRadius;
    DeviceInitable* m_cameraInputViewportCallback;

#ifdef TWEAK_ENABLED
    TweakWindow* m_tweakWindow;
#endif

    FrameStatsHelper m_frameStatsHelper;
};
