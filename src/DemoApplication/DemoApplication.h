// nothing other than Application.cpp actually needs to include this
// it just feels cleaner to have the class definition in a header

#include "stdafx.h"
#include "System/Application.h"
#include "DemoApplication/AppResourcesWrapper.h"
#include "DemoApplication/DefaultGlobalLights.h"
#include "DemoApplication/DummyTweakClass.h"
#include "DemoApplication/PlaceholderCullableObjects.h"

#include "System/FileSystem.h"
#include "System/Input.h"
#include "System/Timer.h"
#include "System/RenderDoc.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/DeviceTimer.h"
#include "Renderer/Scene/Scene.h"
#include "Renderer/Scene/Renderer/ImmediateSceneRenderer.h"
#include "Renderer/Scene/Renderer/FrustumCulledSceneRenderer.h"
#include "RenderAPI/Core/Camera/Frustum.h"
#include "Renderer/Camera/CameraInput.h"
#ifdef _WINDOWS
#include "Tweak/TweakSystem/TweakSystem.h"
#include "Tweak/TweakWindow/TweakWindow.h"
#endif
#include "Renderer/DebugUtil/DebugLocator.h"
#include "Renderer/DebugUtil/DebugSphere.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "Renderer/DebugUtil/DebugBounds.h"
#include "RenderAPI/Core/Light/Light.h"
#include "Renderer/Landscape/LandscapeSceneObject.h"
#include "Renderer/Landscape/Water.h"
#include "Renderer/Landscape/World.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "Renderer/View/View.h"
#include "Renderer/View/ViewLighting.h"
#include "Renderer/View/ReflectionView.h"
#include "Renderer/Pass/Base/Graph.h"
#include "System/Log.h"
#include "Maths/Smooth.h"

#include "Renderer/View/ReflectionView.h"
#include "RenderAPI/DeviceTimer.h"
#include "Maths/Smooth.h"
#include "Tweak/Tweak.h"

// postproc include
#include "Renderer/Pass/SceneRenderer/MainPass/ForwardSceneGraphNode.h"
#include "Renderer/Pass/SceneRenderer/MainPass/DeferredSceneGraphNode.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowCasterSceneGraphNode.h"
#include "Renderer/Pass/Utility/DebugGraphNode.h"
#include "Renderer/Pass/Utility/CopyGraphNode.h"
#include "Renderer/Pass/Effects/TAAGraphNode.h"
#include "Renderer/Pass/Effects/BloomGraphNode.h"
#include "Renderer/Pass/Effects/ToneMapGraphNode.h"
#include "Renderer/Pass/Effects/GodRaysGraphNode.h"
#include "Renderer/Pass/Effects/SSAOGraphNode.h"
#include "Renderer/Pass/Effects/ToonShaderGraphNode.h"
#include "Renderer/Pass/Effects/AntiAliasGraphNode.h"
#include "Renderer/Pass/Effects/ChromaticShiftGraphNode.h"
#include "Renderer/Pass/Effects/ASSAOGraphNode.h"

// seems a bit mad not defining this in a header, but it does make adding classes to this file a lot simpler
class RenderApplication : public Application
{
public:
    RenderApplication();

    void LoadConfig() override;
    std::vector<ApplicationOption>& GetOptions() override { return m_applicationOptions; }
    void GatherSamples(std::vector<std::string>& samples, int& defaultSample) override;
    void SetArguments(const std::vector<std::string>& arguments) override;

    bool Init(const ApplicationInitData& initData, const size_t initDataSize) override;
    void PreTick() override;
    bool Tick(const ApplicationTickData& tickData) override;
    void Done() override;

private:
    void InitScene(const ApplicationInitData& initData);
    void DoneScene();

    void UpdateCameraAspectRatio();
    void SetDeferredLightsOnViewLighting(ViewLighting& viewLighting, const glm::vec3& sceneCentre, float sceneRadius, const float dt);

    void LoadOptions(int& defaultSample);
    void SaveOptions();

    bool UseGBufferOnlyHalfRes() const;

    std::vector<ApplicationOption> m_applicationOptions;

    struct Sample
    {
        Sample(const char* description, const char* firstFilename = nullptr, float scale = 1.0f, int loadFlags = 0)
            : m_description(description)
            , m_scale(scale)
            , m_loadFlags(loadFlags)
            , m_rot(0, 0, 0)
            , m_ambient(0.2f)
            , m_terrainTest(false)
            , m_worldTest(false)
        {
            if (firstFilename)
                m_filenames.push_back(firstFilename);
        }

        void AddFile(const char* filename)
        {
            m_filenames.push_back(filename);
        }

        std::string m_description;
        bool m_terrainTest; // TODO: ideally we'd have smoe kind of sample hierarchy instead, eg. MeshSample
        bool m_worldTest;   // 
        std::vector<std::string> m_filenames;
        float m_scale;
        int m_loadFlags;
        float m_zoom = 1.0f;
        glm::vec3 m_rot;
        bool m_sceneHasLights = false;
        bool m_orbitCamera = true;
        float m_ambient;
    };
    std::string m_iniFilename;
    std::vector<Sample> m_samples;
    int m_chosenSample;

    struct NativeOptions
    {
        bool m_windowed = true;
        bool m_culling = true;
        bool m_deferred = true;
        bool m_tiledLighting = true;
        bool m_postProc = true;
        bool m_halfRes = false;
        bool m_shadows = true;
        bool m_extraDeferredLights = false;
        bool m_terrainWater = true;
    } m_options;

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
    SceneGraphNode* m_reflectionSceneGraphNode;
    LandscapeSceneObject* m_landscapeSceneObject;
    PlaceholderCullableObjects* m_cullables;

    World* m_world;

    Smooth<32> m_dtSmoother;

    DefaultGlobalLights* m_defaultGlobalLights;
    DummyTweakClass* m_dummy;

    Graph* m_graph;
    ShadowCasterSceneGraphNode* m_shadowCasterSceneGraphNode;
    SceneGraphNode* m_mainSceneGraphNode;
    DebugGraphNode* m_debugGraphNode;
    Scene* m_scene;

    glm::vec3 m_sceneCentre;
    float m_sceneRadius;
    DeviceInitable* m_cameraInputViewportCallback;

#ifdef TWEAK_ENABLED
    TweakWindow* m_tweakWindow;
#endif
};
