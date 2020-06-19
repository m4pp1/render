// render.cpp : Defines the entry point for the application.
//

#include "stdafx.h"
#include "System/Main.h"

#include "System/FileSystem.h"
#include "System/Input.h"
#include "System/Timer.h"
#include "System/RenderDoc.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/DeviceTimer.h"
#include "Renderer/Scene/Scene.h"
#include "Renderer/Scene/Renderer/ImmediateSceneRenderer.h"
#include "Renderer/Scene/Renderer/FrustumCulledSceneRenderer.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "Renderer/Camera/CameraInput.h"
#include "Tweak/Tweak.h"
#ifdef _WINDOWS
#include "Tweak/TweakSystem/TweakSystem.h"
#include "Tweak/TweakWindow/TweakWindow.h"
#endif
#include "Renderer/DebugUtil/DebugLocator.h"
#include "Renderer/DebugUtil/DebugSphere.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "Renderer/DebugUtil/DebugBounds.h"
#include "RenderAPI/Core/Light/Light.h"
#include "Renderer/Scene/Resources/Resources.h"
#include "Renderer/Landscape/LandscapeSceneObject.h"
#include "Renderer/Landscape/Water.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "Renderer/View/View.h"
#include "Renderer/View/ViewLighting.h"
#include "Renderer/View/ReflectionView.h"
#include "Renderer/Pass/Chain/PassChain.h"
#include "System/Log.h"
#include "Maths/Smooth.h"

#include "Renderer/Loader/AssImp/AssImpSceneLoader.h"
#include "Renderer/Loader/PSK/PSKLoader.h"
#include "Renderer/Loader/W2Mesh/W2MeshLoader.h"

// postproc include
#include "Renderer/Pass/SceneRenderer/ForwardSceneRendererPass.h"
#include "Renderer/Pass/SceneRenderer/DeferredSceneRendererPass.h"
#include "Renderer/Pass/Utility/DebugPass.h"
#include "Renderer/Pass/Utility/CopyPass.h"
#include "Renderer/Pass/Effects/TAAPass.h"
#include "Renderer/Pass/Effects/BloomPass.h"
#include "Renderer/Pass/Effects/ToneMapPass.h"
#include "Renderer/Pass/Effects/GodRaysPass.h"
#include "Renderer/Pass/Effects/SSAOPass.h"
#include "Renderer/Pass/Effects/ToonShaderPass.h"
#include "Renderer/Pass/Effects/AntiAliasPass.h"
#include "Renderer/Pass/Effects/ChromaticShiftPass.h"
#include "Renderer/Pass/Effects/ASSAOPass.h"

// SkySphere
#include "Renderer/Mesh/UnitSphere.h"
#include "Renderer/Material/GenericMaterial.h"

#include <math.h>

float ambient = 0.2f;

#define USE_DEFERRED_RENDERER
#define ENABLE_SCENE_OBJECT_CULLING // TODO: strange spike when we go to zero objects. SetObjectRenderData() in SubPass was added to fix crash. relevant?
//#define USE_STUB_PASS // nb. need to comment CameraView::DebugRender() out of DebugPass
//#define GLOBAL_POS_LIGHT
//#define SKINANDBONES_REF_TEST
//#define TERRAIN_TEST
//#define TERRAIN_TEST_GOD_RAYS
#define TERRAIN_TEST_WATER_EDGE
//#define DEBUG_RENDER_UNIT_CUBE

#define USE_INTEL_SSAO
#define USE_TAA

const char* g_models[] =
{
    "models/duck.dae",
    "models/teapots.dae",
    "models/hierarchy.lwo",
    //"models/kwxport_test_vcolors.dae",
    "models/bob.md5mesh",
    //"models/ladybug/ladybug.dae",
    //"models/ladybug/a/ladybug-unrot.fbx",
    //"models/ladybug/a/ladybug-yrot180.fbx",
    //"models/ladybug/a/ladybug-safe-only-yrots.fbx",
    "models/ladybug/a/ladybug.fbx",
    "models/teapot_instancenodes.dae",
    "models/Kabelende/Cableender.fbx",
    "models/karen/Karen_Suit.dae",
    "models/cube/normal/cube.fbx",
    "models/cube/spec/cube.fbx",
    "models/acc/PC_ShaoJun.psk",
    "models/acc/PC_Orelov.psk",
    "C:/Users/mappy/Documents/FX Composer 2/Projects/Project2/Document1.dae",
    "models/FX Composer/Project2/Document1.dae",
    "models/alex/Alex.FBX",
    "models/monkey/monkey.obj",
    "models/Lara_Croft/Lara_Croft.obj",
    "models/Olga Segova/olga.obj",
    "models/witcher3/triss1_export/triss1.obj",
    "models/witcher3/triss1_w2mesh/body_01_wa__triss.w2mesh",
    "models/witcher3/triss1_w2mesh/he_01_wa__triss.w2mesh",
    "models/witcher3/triss1_w2mesh/eye__iris__bottle_green.w2mi",
    "models/sponza/sponza.obj",
};
const char* g_forceModel = 
    //"models/bob.md5mesh"
    //"models/hierarchy.lwo"
    //"models/alex/Alex.FBX"
    //"models/cube/normal/cube.fbx"
    //"models/ladybug/a/ladybug.fbx"
    //"models/Lara_Croft/Lara_Croft.obj"
    //"models/monkey/monkey.obj"
    //"models/duck.dae"
    //"models/acc/PC_ShaoJun.psk"
    //"models/acc/PC_Orelov.psk"
    //"models/karen/Karen_Suit.dae"
    //"models/witcher3/triss1_export/triss1.obj"
    //"models/witcher3/triss1_w2mesh/body_01_wa__triss.w2mesh"
    //"models/witcher3/triss1_w2mesh/he_01_wa__triss.w2mesh"
    "models/sponza/sponza.obj"
    ;

class DefaultGlobalLights : public TweakClass
{
public:
    DefaultGlobalLights()
    {
        #ifdef GLOBAL_POS_LIGHT
        m_global.m_vector = DirectX::XMFLOAT3(-20, 50, 0); m_global.m_radius = 50.0f;
        //DirectX::XMStoreFloat3(&light.m_vector, camera.GetEyePos()); m_global.m_radius = 150.0f;
        m_global.m_isPoint = true;
        #else
        m_global.m_vector = glm::vec3(0, 0.0f, -1);
        //m_global.m_vector = DirectX::XMFLOAT3(0.5f, 1.0f, -0.5f);
        m_global.m_isPoint = false;
        #endif

        #ifdef SKINANDBONES_REF_TEST
        m_global.m_vector = DirectX::XMFLOAT3(-1000.0f, 200.0f, 0);
        m_global.m_worldSpaceDirectional = true;
        #endif

        #ifdef TERRAIN_TEST
        m_global.m_vector = glm::vec3(0.42f, 0.39f, 0.23f);
        m_global.m_worldSpaceDirectional = true;
        #endif

        m_global.m_colour = glm::vec3(1.0f, 1.0f, 1.0f);
    }

    void AddTweakables()
    {
        RegisterRangedFloat("GlobalLight.Ambient", ambient, 0, 1);
        RegisterRangedFloat3("GlobalLight.Colour", m_global.m_colour, TweakClass::AxisType_RGB, 0, 1);
        RegisterRangedFloat3("GlobalLight.Vector", m_global.m_vector, TweakClass::AxisType_XYZ, -1, 1);
        RegisterBool("GlobalLight.WorldSpace", m_global.m_worldSpaceDirectional);
    }

    void SetOnViewLighting(ViewLighting& viewLighting)
    {
        glm::vec3 ambientLight(ambient);

        #ifdef GLOBAL_POS_LIGHT
        #else
        m_global.SetName(m_global.m_isPoint ? "WorldPosLight" : (m_global.m_worldSpaceDirectional ? "WorldDirLight" : "ViewDirLight"));
        #endif

        viewLighting.SetGlobalLights(ambientLight, &m_global, 1);
    }

    const glm::vec3& GetGlobalLightVector() const { return m_global.m_vector; }

private:
    Light m_global;
};

void SetDeferredLightsOnViewLighting(ViewLighting& viewLighting, const glm::vec3& sceneCentre, float sceneRadius, const float dt)
{
    static float time = 0;

#if 1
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
#else
    const size_t numDeferredLights = 1;
    Light deferredLights[numDeferredLights];
    DirectX::XMVECTOR pos = DirectX::XMVectorAdd(sceneCentre, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0, 10)));
    //Sphere::Queue(pos, 10.0f, true);
    deferredLights[0].m_isPoint = true;
    deferredLights[0].m_radius = 10.0f;
    deferredLights[0].m_colour = DirectX::XMFLOAT3(1, 1, 1);
    DirectX::XMStoreFloat3(&deferredLights[0].m_vector, pos);
#endif

    viewLighting.SetDeferredLights(deferredLights, numDeferredLights);
    
    time += dt;
}

class DummyTweakClass : public TweakClass
{
public:
    DummyTweakClass()
        : m_needsReload(false)
        , m_debugDeferredLights(true)
    {
        //RegisterFloat("float", m_float, ECallback_Float);
        RegisterCallback("Reload", ECallback_Reload);
        RegisterBool("Debug deferred lights", m_debugDeferredLights);
    }

    void TweakEventRaised(int id)
    {
        if (id == ECallback_Reload)
        {
            m_needsReload = true; // checked and cleared externally
        }
    }

    bool m_needsReload;
    bool m_debugDeferredLights;

private:
    enum
    {
        ECallback_Float,
        ECallback_Reload,
    };

    float m_float;
};

class SkySphere : public SceneObject
{
public:
    SkySphere(Device* device)
    {
        SetName("DummySky");

        RasteriserStateSetup rsSetup;
        rsSetup.m_cullMode = CullMode_Front;

        DepthStencilStateSetup dsSetup;
        dsSetup.m_depthTest = false;
        dsSetup.m_stencilClear = true;

        BlendStateSetup bsSetup;

        GenericMaterialSetup matSetup;
        matSetup.m_name = "DummySky";
        matSetup.m_genericFrag.m_matDiffuseColour = glm::vec4(0.0f, 0.2f, 0.4f, 0);

        std::vector<std::string> defines;
        defines.push_back("DIFFUSE_COLOUR");

        m_unitSphere = new UnitSphere(
            device, rsSetup, dsSetup, bsSetup,
            32, 32, false, !InSkyBoxPass, false,
            &matSetup, &defines, 
            "GenericVertex.hlsl",
            "GenericPixel.hlsl"
        );

        if (InSkyBoxPass)
            m_sceneRenderPassMask = (1 << SceneRenderPass_SkyBox);

        float half = 0.5f;
        m_bounds.Set(
            glm::vec3(-half, -half, -half),
            glm::vec3(+half, +half, +half));

        m_scale = 100.0f;
    }

    ~SkySphere()
    {
        delete m_unitSphere;
    }

    void SetPos(const glm::vec3& pos)
    {
        glm::matrix matrix = glm::scale(glm::vec3(m_scale));
        glm::matrix translateMatrix = glm::translate(pos);
        matrix = glm::mul(matrix, translateMatrix);
        SetLocalMatrix(matrix);
    }

protected:
    void Update(Scene* scene, float dt) override
    {
    }

    void Render(Device* device, const ObjectRenderData& objectRenderData, const SceneRenderPass sceneRenderPass) const override
    {
        //assert(sceneRenderPass == SceneRenderPass_SkyBox);

        m_unitSphere->Render(device, objectRenderData.m_worldMatrix);
    }

private:
    const bool InSkyBoxPass = true;
    UnitSphere* m_unitSphere;
    float m_scale;
};

// slightly weirdly, there is nowhere in the main loop you can render debug geometry
class UnitCube : public SceneObject
{
public:
    UnitCube() : SceneObject() 
    {
        float half = 0.5f;
        m_bounds.Set(
            glm::vec3(-half, -half, -half),
            glm::vec3(+half, +half, +half));
    }

protected:
    void Render(Device* device, const ObjectRenderData& objectRenderData, const SceneRenderPass sceneRenderPass) const override
    {
        DebugBounds::Queue(GetLocalBounds(), objectRenderData.m_worldMatrix, true);

        // bugged
        //float tiny = 0.5f;
        //DirectX::XMMATRIX tinyMatrix = DirectX::XMMatrixScaling(tiny, tiny, tiny);
        //DebugBounds::Queue(GetLocalBounds(), tiny * objectRenderData.m_worldMatrix, true);
    }
};

#ifdef TERRAIN_TEST
class PlaceholderCullableObjects
{
public:
    PlaceholderCullableObjects(Scene& scene)
    {
        // from default POV, these are
        glm::vec3 pos[] =
        {
            { +5, 0, +5 },  // top left
#if 1
            { +5, 0, -5 },  // top right
            { -5, 0, +5 },  // bottom left
            { -5, 0, -5 },  // bottom right
#endif
        };

        const char* name[]=
        {
            "TL",
            "TR",
            "BL",
            "BR",
        };

        float cullDist = 20.0f;
        float fadeDist = 10.0f;

        for (int i = 0; i < ARRAY_SIZE(pos); ++i)
        {
            ResourceParams params;
            params.SetFlags(ResourceParams::LoadFlags_ForceTransparent | ResourceParams::LoadFlags_ForceBackfaceCulling);
            params.AddPixelShaderDefine(ShaderDefine("OBJECT_FADE", ""));

            SceneObject* object = scene.Import("models/cube/normal/cube.fbx", params);
            object->SetCullAndFadeDistances(cullDist, fadeDist);

            glm::matrix matrix = glm::translate(pos[i]);
            object->SetLocalMatrix(matrix);
        }
    }

    void Update()
    {
    }
};
#endif

#ifdef USE_STUB_PASS
class StubPass : public Pass
{
public:
    StubPass()
        : Pass("StubPass")
    {
    }

    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups) override
    {
        SubPassSetup setup(templateData, "copy");
        setup.AddFragFileInput("g_colourTexture", "texture.jpg");
        setup.AddColourOutput("stubTarget");
        setup.SetVertShader("StubVertex.hlsl");
        setup.SetFragShader("StubPixel.hlsl");
        setup.SetIsResult();
        subPassSetups.push_back(setup);
    }
};
#endif

class AppResourcesWrapper : public ResourcesWrapper
{
public:
    void Init()
    {
        Resources::Init();
        Resources::RegisterLoader(new PSKResourceLoader);
        Resources::RegisterLoader(new W2MeshResourceLoader);
        Resources::RegisterLoader(new AssImpMeshResourceLoader);
    }
    void Done()
    {
        Resources::Done();
    }
};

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

    std::vector<ApplicationOption> m_applicationOptions;

    byte* m_initData;
    size_t m_initDataSize;

    // all of this has scene scope i think
    // possibly we could even create a class to hold it to clarify this
    AppResourcesWrapper m_resourcesWrapper;
    Device* m_device;
    Camera* m_camera;
    View* m_mainView;
#ifdef TERRAIN_TEST
    ReflectionView* m_reflectionView;
    SceneRendererPass* m_reflectionSceneRenderPass;
    LandscapeSceneObject* m_landscapeSceneObject;
    PlaceholderCullableObjects* m_cullables;
#endif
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

Application* gApplication = new RenderApplication;

bool RenderApplication::Init(const ApplicationInitData& initData, const size_t initDataSize, std::vector<std::string>& models)
{
    m_initData = new byte[initDataSize];
    memcpy(m_initData, &initData, initDataSize);

    Input::Init(initData);
    FileSystem::Init();
    RenderDoc::Init();

    for (size_t i = 0; i < ARRAY_SIZE(g_models); ++i)
        models.push_back(g_models[i]);

    InitScene(initData);
    return true;
}

void RenderApplication::InitScene(const ApplicationInitData& initData)
{
    LightingConfig lightingConfig;
#ifdef GLOBAL_POS_LIGHT
    lightingConfig.AddPointLight();
#else
    lightingConfig.AddDirLight();
#endif

#ifdef TWEAK_ENABLED
    m_tweakWindow = new TweakWindow(initData);
#endif
    //redo:
    m_device = new Device(initData, lightingConfig, &m_resourcesWrapper); // additional scope block to ensure device is destructed last
    {
        m_camera = new Camera;
        Camera::PerspectiveVars cameraPerspectiveVars;
        cameraPerspectiveVars.m_aspect = m_device->GetAspect();
        m_camera->SetPerspectiveVars(cameraPerspectiveVars);

        //
        m_mainView = new View;
        //#ifdef TERRAIN_TEST
        //m_mainView->SetViewName("MainView");
        //#endif

        m_passChain = new PassChain(ResourceName("main"));
        m_device->RegisterAttachable(m_passChain);

#ifdef USE_STUB_PASS
        m_passChain->Setup_AddPass(new StubPass);
        m_passChain->Setup_AddPass(m_debugPostProcess = new DebugPass);
        m_device->RegisterInitable(m_debugPostProcess);

        m_device->Attach();
#else
        bool hasSkyBox = false;

#ifdef TERRAIN_TEST
        hasSkyBox = true;

        const int reflectionDownsample = 1;//2;
        m_reflectionSceneRenderPass = new ForwardSceneRendererRenderPass("reflectionScene", DeviceRenderTargetFormat_ARGB_U8, reflectionDownsample, "reflectionDepth", hasSkyBox);
        m_passChain->Setup_AddPass(m_reflectionSceneRenderPass);
#endif
#ifdef USE_DEFERRED_RENDERER
        #ifdef USE_TAA
        VelocityFormat velocityFormat = TAAPass::VelocityU8 ? VelocityFormat_U8 : VelocityFormat_U16;
        #else
        VelocityFormat velocityFormat = VelocityFormat_None;
        #endif

        m_mainSceneRenderPass = new DeferredSceneRendererRenderPass("mainScene", DeviceRenderTargetFormat_ARGB_Float, 1, Pass::SubPassSetup::AttachmentNameDepth, hasSkyBox, velocityFormat);
#else
        m_mainSceneRenderPass = new ForwardSceneRendererRenderPass("mainScene", DeviceRenderTargetFormat_ARGB_Float, 1, Pass::SubPassSetup::AttachmentNameDepth, hasSkyBox);
#endif
        m_passChain->Setup_AddPass(m_mainSceneRenderPass);

#ifdef TERRAIN_TEST
        WaterPass* waterPass = new WaterPass(m_device);
        m_passChain->Setup_AddPass(waterPass);
#endif

        m_debugPostProcess = new DebugPass;
        m_device->RegisterInitable(m_debugPostProcess);

        m_passChain->Setup_AddPass(new ToneMapPass);
#ifdef USE_DEFERRED_RENDERER                                            // deferred renderer requirements:
        m_passChain->Setup_AddPass(new ToonShaderPass(m_device)); // needs diffuse and lighting output textures

#ifdef USE_INTEL_SSAO
        bool enableIntelSSAO = true;
#else
        bool enableIntelSSAO = false;
#endif

        m_passChain->Setup_AddPass(new ASSAOPass(enableIntelSSAO)); // currently, this does need normals, but ultimately it won't
        m_passChain->Setup_AddPass(new SSAOPass(m_device, !enableIntelSSAO));        // needs normals
#endif
        m_passChain->Setup_AddPass(new BloomPass);
#ifdef TERRAIN_TEST
        GodRaysPass* godRaysPass = new GodRaysPass;
        m_passChain->Setup_AddPass(godRaysPass);
#endif
        m_passChain->Setup_AddPass(new ChromaticShiftPass);
#ifdef USE_DEFERRED_RENDERER // velocity and normals only available in deferred
#ifdef USE_TAA
        m_passChain->Setup_AddPass(new TAAPass(m_mainView));
#else
        m_passChain->Setup_AddPass(new AntiAliasPass);
#endif
#endif
        m_passChain->Setup_AddPass(m_debugPostProcess);
        m_passChain->Setup_AddPass(new CopyPass); // TODO: can we remove this?

        {
            Timer timer;
            Log("Attach()\n");
            m_device->Attach();
            Log("done in %.02f seconds\n", timer.Update());
        }

        m_dummy = new DummyTweakClass;
#ifdef ENABLE_SCENE_OBJECT_CULLING
        m_scene = new Scene(new FrustumCulledSceneRenderer());
#else
        m_scene = new Scene(new ImmediateSceneRenderer());
#endif

        bool sceneHasLights = false; // TODO: improve on this

#ifdef TWEAK_ENABLED
//TweakSystem::Get().Dump();
#endif

        CameraInput::Init();
        m_cameraInputViewportCallback = CameraInput::CreateInitable();
        m_device->RegisterInitable(m_cameraInputViewportCallback);

#if defined(SKINANDBONES_REF_TEST)
        SceneObject* obj = scene.Import("models/box.ms3d"); g_cameraZoom = 20.0f;
#elif defined(TERRAIN_TEST)
        m_landscapeSceneObject = new LandscapeSceneObject(m_device, "0011-emergent-landscapes-blur-reduced.jpg", "seamask-blur-reduced.tga", waterPass, godRaysPass);
        m_reflectionView = new ReflectionView(m_device, lightingConfig);

        m_scene->AddObject(m_landscapeSceneObject);

        m_cullables = new PlaceholderCullableObjects(*m_scene);
#else
        ambient = 0.2f;

        // - attempt to chose a reasonable default zoom for the model based on radius (but there are still issues tbh)
        // - probably move 'scale' up into the models definition, then ensure we use them when g_forceModel is set, below will do for now though.
        //   manual scale values here do help though, as they keep camera movement consistent
        // - DEBUG_RENDER_UNIT_CUBE can be used to help set a reasonable scale value and resolve offset issues
        const char* name = g_forceModel ? g_forceModel : g_models[0];
        int loadFlags = 0;
        bool orbitCamera = true;
        float scale = 1.0f;

        if (strstr(name, "duck"))
        {
            loadFlags = ResourceParams::LoadFlags_NoLights; CameraInput::SetRot(glm::vec3(-2.86f, 0, 0.38f)); CameraInput::SetZoom(1.56f); ambient = 0.01f;
        }
        else if (strstr(name, "bob.md5mesh"))
        {
            loadFlags = ResourceParams::LoadFlags_NoLights;
            CameraInput::SetZoom(50.0f); // << fudge: calculated bounding is wrong
        }
        else if (strstr(name, "ladybug"))
        {
            CameraInput::SetRot(glm::vec3(-76.7601624f, 0, 6.80737782f));
            scale = 1.0f / 35.0f;//CameraInput::SetZoom(35.0f); << beware: adjusting the scale exposes bug in debug rendering lights
            sceneHasLights = true;
        }
        else if (strstr(name, "PC_ShaoJun") || strstr(name, "PC_Orelov"))
        {
            CameraInput::SetRot(glm::vec3((float)-M_PI, 0, 0));
            scale = 1.0f / 100.0f;
            //sceneHasLights = true;
            if (strstr(name, "PC_ShaoJun"))
                ambient = 0.3f;
        }
        else if (strstr(name, "Lara_Croft"))
            scale = 0.25f; // possible bounding error, not framed without this, but it's a more sensible scale anyway
        else if (strstr(name, "monkey"))
            scale = 1.0f / 200.0f;
        else if (strstr(name, "cube"))
            scale = 0.5f; // give a little border
        else if (strstr(name, "Cableender"))
            scale = 1.0f / 300.0f;
        else if (strstr(name, "Karen_Suit"))
            scale = 15.0f;
        else if (strstr(name, "olga.obj"))
            scale = 0.25f; // weirdly off centre. is probably breaking radius code
        else if (strstr(name, "Document1.dae"))
        {
            CameraInput::SetRot(glm::vec3(2.16f, 0, 0.17f));
            CameraInput::SetZoom(4.56f);
            sceneHasLights = true;
        }
        else if (strstr(name, "Alex.FBX"))
        {
            CameraInput::SetRot(glm::vec3((float)-M_PI, 0, 0));
            scale = 1.0f / 60.0f;
            //CameraInput::SetZoom(30.0f);
            ambient = 0.3f;
        }
        else if (strstr(name, "sponza.obj"))
        {
            // TODO: set params.m_scale here, or something like that to avoid the hack in AssImpSceneLoader.cpp
            CameraInput::SetOrbitCamera(false);
            CameraInput::SetPos(glm::vec3(/*8.66f, 2.85f, 0.49f*/0, 0, 0));
            CameraInput::SetRot(glm::vec3((float)-M_PI, 0, 0));
            CameraInput::SetZoom(1.0f);
            ambient = 0.3f;
            orbitCamera = false;
            scale = 0.01f;
        }
        else if (strstr(name, "triss.w2mesh"))
            scale = 0.5f;

#if defined(VULKAN) && 0
        // VULKAN_TODO: load something once we're ticking
#else
        ResourceParams params;
        params.SetFlags(loadFlags);
        params.SetScale(scale);
        m_scene->Import(name, params);

        if (!strcmp(name, "models/witcher3/triss1_w2mesh/body_01_wa__triss.w2mesh"))
        {
            // load some skin too
            // 1/4 = ?
            // 2 = bloody hands
            //m_scene->Import("models/witcher3/triss1_w2mesh/t_04_wa__body_triss.w2mesh", params);

            // sleeves
            m_scene->Import("models/witcher3/triss1_w2mesh/body_01_wa__triss_sleeve.w2mesh", params);

            // head
            m_scene->Import("models/witcher3/triss1_w2mesh/h_01_wa__triss.w2mesh", params);

            // hair
            m_scene->Import("models/witcher3/triss1_w2mesh/c_01_wa__triss.w2mesh", params);

            // eyes, mouth etc
            m_scene->Import("models/witcher3/triss1_w2mesh/he_01_wa__triss.w2mesh", params);

            // chest and hands
            m_scene->Import("models/witcher3/triss1_w2mesh/t_02_wa__body_triss.w2mesh", params);

            // necklace
            m_scene->Import("models/witcher3/triss1_w2mesh/necklace_01_wa__triss.w2mesh", params);
        }
#endif
#endif

        m_defaultGlobalLights = new DefaultGlobalLights;
        if (!sceneHasLights)
            m_defaultGlobalLights->AddTweakables();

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

#if !defined(TERRAIN_TEST)
        SkySphere* skySphere = new SkySphere(m_device);
        skySphere->SetPos(m_sceneCentre);
        m_scene->AddObject(skySphere);
#endif

#ifdef DEBUG_RENDER_UNIT_CUBE
        SceneObject* unitCube = new UnitCube();
        scene.AddObject(unitCube);
#endif

#if !defined(TERRAIN_TEST)
        if (orbitCamera) // otherwise we just muck up the position we set
            CameraInput::InitForScene(m_sceneCentre, m_sceneRadius);
#endif

#ifdef TERRAIN_TEST
#ifdef TERRAIN_TEST_GOD_RAYS
        CameraInput::SetPos(DirectX::XMFLOAT3(/*2.01f, 0.37f, 0.88f*/-5.65f, 0.38f, 1.67f));
#else
        CameraInput::SetPos(glm::vec3(0, 1.0f, 0));
#endif

#ifdef TERRAIN_TEST_GOD_RAYS
        CameraInput::SetRot(DirectX::XMFLOAT3(/*0.78f, 0.0f, 0.02f*/7.55f, 0.0f, 0.12f));
        CameraInput::SetZoom(15.5f);
        CameraInput::NextCamera();
#else

#ifdef TERRAIN_TEST_WATER_EDGE
        CameraInput::SetOrbitCamera(false);
        CameraInput::SetPos(glm::vec3(-9.48f, 0.57f, -0.29f));
        CameraInput::SetRot(glm::vec3(-4.73f, 0, 0.09f));
#else
        CameraInput::SetRot(DirectX::XMFLOAT3(0.06f, 0, 0.67f));
        CameraInput::SetZoom(15.5f);
#endif

#endif

        CameraInput::SetupForTerrain();
#endif
#endif
    }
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

#ifdef USE_STUB_PASS
    m_device->BeginFrame();
    m_device->BeginView();
#else
    Input::Update(dt);

    CameraInput::Update(m_device, m_camera, dt);

    #ifdef TERRAIN_TEST
    // during scene update, we'll call LandscapeSceneObject::Update()
    // (confusingly?) this will call WaterPass::LandscapeUpdate()
    // which uses ReflectionView::Water_GetVars() to read g_ReflectionView->m_camera().
    // so we need to update ReflectionView's camera before Scene::Update()
    m_reflectionView->UpdateCameraFrom(m_camera);
    #endif

    // setup a default set of lights
    // these will then be overriden by Scene::Update() if any SceneObjectLights are in the Scene
    ViewLighting viewLighting;
    m_defaultGlobalLights->SetOnViewLighting(viewLighting);
#ifdef USE_DEFERRED_RENDERER
    if (m_dummy->m_debugDeferredLights)
        SetDeferredLightsOnViewLighting(viewLighting, m_sceneCentre, m_sceneRadius, dt);
#endif

    m_scene->Update(dt);

    #ifdef TERRAIN_TEST
    m_cullables->Update();
    m_landscapeSceneObject->Update(dt, m_defaultGlobalLights->GetGlobalLightVector()); // TODO: this shouldn't exist!
    #endif

    #ifdef SKINANDBONES_REF_TEST
    DirectX::XMMATRIX objRot = DirectX::XMMatrixRotationRollPitchYaw(0.5f, 0, 0.5f);
    obj->SetLocalMatrix(objRot);
    #endif

    #ifdef TWEAK_ENABLED
    TweakSystem::Get().Poll();
    #endif

    m_dtSmoother.Update(dt);
    dt = m_dtSmoother.Get();
    m_debugPostProcess->SetStats(lastFrameStats); // render stats

    PassTimingVector timings;
    m_device->PopulatePassTimings(timings); // on vulkan this information is actually updated after BeginFrame(), but a little latency seems ok
    m_debugPostProcess->SetPassTimings(timings);

	m_device->BeginFrame();

    m_scene->ApplySceneLightsToViewLighting(m_device->GetLightingConfig(), viewLighting);

    #ifdef TERRAIN_TEST
    m_reflectionSceneRenderPass->Configure(m_reflectionView, m_camera, m_scene, viewLighting);
    #endif

    m_mainSceneRenderPass->Configure(m_mainView, m_camera, m_scene, viewLighting);
#endif

    // we need a Pass, but if we wrap the pass inside the View
    // - you're forced to use Views, which wasn't the design i wanted
    // - you can't add you own debug rendering
    m_passChain->Begin(m_device);
    {
        //mainView.Render(&device, &camera, scene, viewLighting);

        // debug rendering moved to DebugPostProcess
    }
    m_passChain->PostProcessAndEnd(m_device);

	// present
    {
        Timer presentTimer;
        m_device->Present(false); // TODO: can we remove this flag?
        m_frameStatsHelper.SetPresentTime(presentTimer.Update());
    }

    #ifdef TERRAIN_TEST
    //device.PopDebugEvent();
    #endif

#ifdef USE_STUB_PASS
#else
    if (/*GetAsyncKeyState('R') || */m_dummy->m_needsReload || tickData.m_forceReload)
    {
        m_dummy->m_needsReload = false;

        DoneScene();
        g_forceModel = tickData.m_forceModel; // feels like we should store this in InitData instead
        InitScene(*((ApplicationInitData*)m_initData));
    }

    m_camera->EndFrame();
#endif

    m_frameStatsHelper.EndTick(tickTicker.Update());

    return true;
}


void RenderApplication::DoneScene()
{
    m_device->Detach();
    m_device->UnregisterInitable(m_cameraInputViewportCallback);
    m_device->UnregisterInitable(m_debugPostProcess);

#ifdef USE_STUB_PASS
    delete m_passChain;
    delete m_device;
#else
    delete m_defaultGlobalLights;
    delete m_cameraInputViewportCallback;
    delete m_scene;
    delete m_dummy;
    delete m_passChain;
    delete m_camera;
    delete m_device;
#ifdef TWEAK_ENABLED
    delete m_tweakWindow;
#endif
#endif
}


void RenderApplication::Done()
{
    DoneScene();
    Input::Done();
}
