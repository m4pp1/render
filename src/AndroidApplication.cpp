#include "stdafx.h"
#include "System/Application.h"
#include "System/Log.h"
#include "System/Android/AndroidApplicationInitData.h"
#include "RenderAPI/Vulkan/Abstractions/Instance.h"
#include "RenderAPI/Vulkan/Abstractions/WindowSurface.h"
#include "RenderAPI/Vulkan/Abstractions/PhysicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/SwapChain.h"
#include "RenderAPI/Vulkan/Abstractions/CommandPool.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/glslang/GLSLangCompiler.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/DeviceTimer.h"
#include "RenderAPI/Device.h"
#include "Renderer/Pass/Chain/PassChain.h"
#include "Renderer/Pass/Utility/DebugPass.h"
#include "Renderer/Pass/SceneRenderer/ForwardSceneRendererPass.h"
#include "Renderer/Pass/SceneRenderer/DeferredSceneRendererPass.h"
#include "Renderer/Scene/Scene.h"
#include "Renderer/Scene/Renderer/ImmediateSceneRenderer.h"
#include "Renderer/Scene/Renderer/FrustumCulledSceneRenderer.h"
#include "Renderer/Scene/Object/SphereSceneObject.h"
#include "Renderer/Scene/Resources/ResourceParams.h"
#include "Renderer/Scene/Resources/Resources.h"
#include "Renderer/Loader/PSK/PSKLoader.h"
#include "Renderer/Loader/AssImp/AssImpSceneLoader.h"
#include "Renderer/Loader/W2Mesh/W2MeshLoader.h"
#include "Renderer/View/View.h"
#include "Renderer/View/ViewLighting.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "Renderer/DebugUtil/DebugLocator.h"
#include "System/Timer.h"
#include "Maths/Smooth.h"

#define ADD_LIGHT
#define USE_CAMERA_INPUT

#ifdef USE_CAMERA_INPUT
#include "System/Input.h"
#include "Renderer/Camera/CameraInput.h"
#endif

class AppResourcesWrapper : public ResourcesWrapper // TODO: this should move to Resources.h
{
public:
    void Init()
    {
        Resources::Init();
        Resources::RegisterLoader(new PSKResourceLoader);
        Resources::RegisterLoader(new AssImpMeshResourceLoader);
        Resources::RegisterLoader(new W2MeshResourceLoader);
    }
    void Done()
    {
        Resources::Done();
    }
};

void SetDeferredLightsOnViewLighting(ViewLighting& viewLighting, const glm::vec3& sceneCentre, float sceneRadius, const float dt)
{
    static float time = 0;

    const size_t numDeferredLights = 64;
    //const size_t numDeferredLights = 2;
    const float ringRadius = sceneRadius * 0.25f;//0.16f;//20.0f;
    const float ringYFreqMul = 4.0f;
    const float ringYMagMul = ringRadius * 0.5f;//10.0f;

    Light deferredLights[numDeferredLights];

    const float twoPi = (float)M_PI * 2.0f;
    const float step = twoPi / (float)numDeferredLights;
    Light* light = &deferredLights[0];
    float f = 0;
    for(unsigned int i = 0; i < numDeferredLights; ++i, f += step, ++light)
    {
        glm::vec3 vec = glm::vec3(0, 0, ringRadius);
        glm::matrix matrix = glm::rotate(f + time, glm::vec3(0,1,0));
        vec = glm::transform(vec, matrix);
        vec += sceneCentre;
        vec += glm::vec3(0, sinf(f * ringYFreqMul) * ringYMagMul, 0);

        DebugLocator::Queue(glm::translate(vec));

        float l = 1.0f;
        light->m_vector = vec;
        light->m_debugRenderflags = Light::DebugRenderFlags_Locator | Light::DebugRenderFlags_Radius;
        light->m_isPoint = /*(i % 2) == 0;*/true;
        light->m_radius = ringYMagMul;// 10.0f;
        light->m_colour = glm::vec3(l, l, l);
        light->SetName("orbit");

        //Sphere::Queue(light->m_vector, light->m_radius, true); << outside View, won't work << nb. lights can be rendered by LIGHT_RENDER_MARKERS
    }

    viewLighting.SetDeferredLights(deferredLights, numDeferredLights);

    time += dt;
}

struct Sample
{
    Sample(const char* description)
        : m_description(description)
    {
    }

    void AddFile(const char* filename)
    {
        m_filenames.push_back(filename);
    }

    const char* m_description;
    std::vector<const char*> m_filenames;
    float m_scale = 1.0f;
    bool m_orbitCamera = true;
};

class RenderApplication : public Application
{
public:
    RenderApplication()
        : Application()
    {
        m_applicationOptions.push_back(ApplicationOption("--culling", "Object culling", m_options.m_culling));
        m_applicationOptions.push_back(ApplicationOption("--deferred", "Deferred rendering", m_options.m_deferred));
    }

    std::vector<ApplicationOption>& GetOptions() override { return m_applicationOptions; }
    void GatherSamples(std::vector<std::string>& samples) override;
    void SetArguments(const std::vector<std::string>& arguments) override;

    bool Init(const ApplicationInitData& initData, const size_t initDataSize, std::vector<std::string>& models) override;
    void PreTick() override;
    bool Tick(const ApplicationTickData& tickData) override;
    void Done() override;

private:
    void UpdateCameraAspectRatio();

    struct NativeOptions
    {
        bool m_culling  = true;
        bool m_deferred = false;
    } m_options;

    std::vector<ApplicationOption> m_applicationOptions;
    std::vector<Sample> m_samples;
    int m_chosenSample;

    AppResourcesWrapper m_resources;
    Device* m_device;
    PassChain* m_passChain;

    SceneRendererPass* m_mainSceneRenderPass;
    DebugPass* m_debugPass;

    Camera* m_camera;
    View* m_mainView;

    Scene* m_scene;
    glm::vec3 m_sceneCentre;
    float m_sceneRadius;
    DeviceInitable* m_cameraInputViewportCallback;

    FrameStatsHelper m_frameStatsHelper;
    Smooth<32> m_dtSmoother;
};

Application* gApplication = new RenderApplication;

void RenderApplication::GatherSamples(std::vector<std::string>& samples)
{
    m_samples.clear();

    {
        Sample sample("orelov");
        sample.AddFile("models/acc/PC_Orelov.psk");
        sample.m_scale = 1.0f / 100.0f;
        m_samples.push_back(sample);
    }

    {
        Sample sample("duck");
        sample.AddFile("models/duck.dae");
        sample.m_scale = 0.25f;
        m_samples.push_back(sample);
    }

    {
        Sample sample("triss");
        sample.AddFile("models/witcher3/triss1_w2mesh/body_01_wa__triss.w2mesh");
        sample.AddFile("models/witcher3/triss1_w2mesh/body_01_wa__triss_sleeve.w2mesh");
        sample.AddFile("models/witcher3/triss1_w2mesh/h_01_wa__triss.w2mesh");
        sample.AddFile("models/witcher3/triss1_w2mesh/c_01_wa__triss.w2mesh");
        sample.AddFile("models/witcher3/triss1_w2mesh/he_01_wa__triss.w2mesh");
        sample.AddFile("models/witcher3/triss1_w2mesh/t_02_wa__body_triss.w2mesh");
        sample.AddFile("models/witcher3/triss1_w2mesh/necklace_01_wa__triss.w2mesh");
        sample.m_scale = 0.75f;
        m_samples.push_back(sample);
    }

    {
        Sample sample("sponza");
        sample.AddFile("models/sponza/sponza.obj");
        sample.m_orbitCamera = false;
        m_samples.push_back(sample);
    }

    for(const Sample& sample : m_samples)
        samples.push_back(sample.m_description);
}

void RenderApplication::SetArguments(const std::vector<std::string>& arguments)
{
    m_chosenSample = -1;

    for(ApplicationOption& option : m_applicationOptions)
        option.m_state = false;

    for(int i = 0; i < arguments.size(); )
    {
        const std::string& arg = arguments[i++];

        if (arg == "--sample")
        {
            if (i < arguments.size())
            {
                const std::string& param = arguments[i++];
                m_chosenSample = atoi(param.c_str());
            }
        }
        else
        {
            for(ApplicationOption& option : m_applicationOptions)
                if (option.m_arg == arg)
                    option.m_state = true;
        }
    }
}

bool RenderApplication::Init(const ApplicationInitData& initData, const size_t initDataSize, std::vector<std::string>& models)
{
    LightingConfig lightingConfig;
    #ifdef ADD_LIGHT
    lightingConfig.AddDirLight();
    #endif
    m_device = new Device(initData, lightingConfig, &m_resources);

    m_passChain = new PassChain(ResourceName("main"));
    m_device->RegisterAttachable(m_passChain);

    if (m_options.m_deferred)
    {
        VelocityFormat velocityFormat = VelocityFormat_None;
        m_mainSceneRenderPass = new DeferredSceneRendererRenderPass("mainScene", DeviceRenderTargetFormat_ARGB_Float, 1, Pass::SubPassSetup::AttachmentNameDepth, false, velocityFormat);
    }
    else
        m_mainSceneRenderPass = new ForwardSceneRendererRenderPass("mainScene", DeviceRenderTargetFormat_ARGB_Float, 1, Pass::SubPassSetup::AttachmentNameDepth, false);
    m_passChain->Setup_AddPass(m_mainSceneRenderPass);

    m_passChain->Setup_AddPass(m_debugPass = new DebugPass);
    m_device->RegisterInitable(m_debugPass);

    m_camera = new Camera;
    UpdateCameraAspectRatio();

    //
    m_mainView = new View;

    if (m_options.m_culling)
        m_scene = new Scene(new FrustumCulledSceneRenderer());
    else
        m_scene = new Scene(new ImmediateSceneRenderer());

    //m_scene->AddObject(new SphereSceneObject(m_device, glm::vec4(1,0,0,1), 0.25f, false));

    // import scene for chosen sample
    assert((uint)m_chosenSample < (uint)m_samples.size());
    const Sample& sample = m_samples[m_chosenSample];

    ResourceParams params;
    params.SetFlags(0);
    params.SetScale(sample.m_scale);
    for(const char* filename : sample.m_filenames)
        m_scene->Import(filename, params);

    Bounds sceneBounds = m_scene->CalcBounds();
    if (sceneBounds.IsInitialised())
    {
        m_sceneCentre = sceneBounds.CalcCentre();
        m_sceneRadius = sceneBounds.CalcRadius();
    }
    else
    {
        m_sceneCentre = glm::vec3(0);
        m_sceneRadius = 10.0f;
    }
#ifdef USE_CAMERA_INPUT
    Input::Init(initData);
    CameraInput::Init();
    CameraInput::InitForScene(m_sceneCentre, m_sceneRadius);
    m_cameraInputViewportCallback = CameraInput::CreateInitable();
    m_device->RegisterInitable(m_cameraInputViewportCallback);
#endif

    if (!sample.m_orbitCamera)
    {
        // TODO: set params.m_scale here, or something like that to avoid the hack in AssImpSceneLoader.cpp
        CameraInput::SetOrbitCamera(false);
        CameraInput::SetPos(glm::vec3(/*8.66f, 2.85f, 0.49f*/0, 0, 0));
        CameraInput::SetRot(glm::vec3((float)-M_PI, 0, 0));
        CameraInput::SetZoom(1.0f);
        //ambient = 0.3f;
        //orbitCamera = false;
        //scale = 0.01f;
    }

    m_device->Attach();

    return true;
}

void RenderApplication::PreTick()
{
    Input::PreMessageLoopUpdate();
}

bool RenderApplication::Tick(const ApplicationTickData& tickData)
{
    FrameStats lastFrameStats;
    float dt = m_frameStatsHelper.BeginTick(lastFrameStats);
    Timer tickTicker;

    float oldWidth = m_device->GetWidth();
    float oldHeight = m_device->GetHeight();

#ifdef USE_CAMERA_INPUT
    Input::Update(dt);
    CameraInput::Update(m_device, m_camera, dt);
#endif
    m_scene->Update(dt);

    m_dtSmoother.Update(dt);
    float dtSmooth = m_dtSmoother.Get();
    m_debugPass->SetStats(lastFrameStats);

    PassTimingVector timings;
    m_device->PopulatePassTimings(timings); // on vulkan this information is actually updated after BeginFrame(), but a little latency seems ok
    m_debugPass->SetPassTimings(timings);

    m_device->BeginFrame();

    #ifdef ADD_LIGHT
    ViewLighting viewLighting;

    float ambient = 0.2f;
    glm::vec3 ambientLight(ambient);

    Light global;
    global.m_vector = glm::vec3(0, 0.0f, -1);
    global.m_isPoint = false;
    global.m_colour = glm::vec3(1.0f, 1.0f, 1.0f);

    viewLighting.SetGlobalLights(ambientLight, &global, 1);
    #endif
    if (m_options.m_deferred)
        SetDeferredLightsOnViewLighting(viewLighting, m_sceneCentre, m_sceneRadius, dt);
    m_mainSceneRenderPass->Configure(m_mainView, m_camera, m_scene, viewLighting);

    // TEMP: we only need this because i don't have a View
    // REMEMBER TO REMOVE THIS
    m_device->BeginView();

    // TODO: clearly it's looking like this should be one function
    // as we can't usefully do anything in the middle afaik
    // (is that true? can we add debug prims?)
    m_passChain->Begin(m_device);
    m_passChain->PostProcessAndEnd(m_device);

    {
        Timer presentTimer;
        m_device->Present(false); // TODO: can we remove this flag?
        m_frameStatsHelper.SetPresentTime(presentTimer.Update());
    }

    m_camera->EndFrame();

    if (m_device->GetWidth() != oldWidth || m_device->GetHeight() != oldHeight)
    {
        // Vulkan::RecreateSwapChain() has been called
        // SwapChain has optionally overridden createInfo.preTransform
        // Vulkan::Attach() has been called, updating the Device width/height
        // we also need to manually do the following
        UpdateCameraAspectRatio();
        DebugText::RecalculateFontSize(m_device);
    }

    m_frameStatsHelper.EndTick(tickTicker.Update());

    return true;
}

void RenderApplication::UpdateCameraAspectRatio()
{
    Camera::PerspectiveVars cameraPerspectiveVars;
    cameraPerspectiveVars.m_aspect = m_device->GetAspect();
    m_camera->SetPerspectiveVars(cameraPerspectiveVars);
}

void RenderApplication::Done()
{
    delete m_scene;
    delete m_mainView;
    delete m_camera;

    m_device->Detach();
    m_device->UnregisterInitable(m_debugPass);
    m_device->UnregisterInitable(m_cameraInputViewportCallback);
    delete m_cameraInputViewportCallback;

    delete m_passChain;

    delete m_device;
}
