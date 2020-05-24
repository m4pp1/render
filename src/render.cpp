// render.cpp : Defines the entry point for the application.
//

#include "stdafx.h"
#include "render.h"

#include "System/FileSystem.h"
#include "System/Input.h"
#include "System/Timer.h"
#include "System/RenderDoc.h"
#include "RenderAPI/Device.h"
#include "Renderer/Scene/Scene.h"
#include "Renderer/Scene/Renderer/ImmediateSceneRenderer.h"
#include "Renderer/Scene/Renderer/FrustumCulledSceneRenderer.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "Renderer/Camera/CameraInput.h"
#include "Tweak/Tweak.h"
#include "Tweak/TweakSystem/TweakSystem.h"
#include "Tweak/TweakWindow/TweakWindow.h"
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

#if 1
const int DisplayW = 1600;//1024;
const int DisplayH = 900;//768;
#else // test at 4k
const int DisplayW = 1920 * 2;
const int DisplayH = 1080 * 2;
#endif
float ambient = 0.2f;

#define USE_DEFERRED_RENDERER
#define ENABLE_SCENE_OBJECT_CULLING // TODO: strange spike when we go to zero objects. SetObjectRenderData() in SubPass was added to fix crash. relevant?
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
    "models\\duck.dae",
    "models\\teapots.dae",
    "models\\hierarchy.lwo",
    //"models\\kwxport_test_vcolors.dae",
    "models\\bob.md5mesh",
    //"models\\ladybug\\ladybug.dae",
    //"models\\ladybug\\a\\ladybug-unrot.fbx",
    //"models\\ladybug\\a\\ladybug-yrot180.fbx",
    //"models\\ladybug\\a\\ladybug-safe-only-yrots.fbx",
    "models\\ladybug\\a\\ladybug.fbx",
    "models\\teapot_instancenodes.dae",
    "models\\Kabelende\\Cableender.fbx",
    "models\\karen\\Karen_Suit.dae",
    "models\\cube\\normal\\cube.fbx",
    "models\\cube\\spec\\cube.fbx",
    "models\\acc\\PC_ShaoJun.psk",
    "models\\acc\\PC_Orelov.psk",
    "C:\\Users\\mappy\\Documents\\FX Composer 2\\Projects\\Project2\\Document1.dae",
    "models\\FX Composer\\Project2\\Document1.dae",
    "models\\alex\\Alex.FBX",
    "models\\monkey\\monkey.obj",
    "models\\Lara_Croft\\Lara_Croft.obj",
    "models\\Olga Segova\\olga.obj",
    "models\\witcher3\\triss1_export\\triss1.obj",
    "models\\witcher3\\triss1_w2mesh\\body_01_wa__triss.w2mesh",
    "models\\witcher3\\triss1_w2mesh\\he_01_wa__triss.w2mesh",
    "models\\witcher3\\triss1_w2mesh\\eye__iris__bottle_green.w2mi",
    "models\\sponza\\sponza.obj",
};
const char* g_forceModel = 
    //"models\\bob.md5mesh"
    //"models\\hierarchy.lwo"
    //"models\\alex\\Alex.FBX"
    //"models\\cube\\normal\\cube.fbx"
    //"models\\ladybug\\a\\ladybug.fbx"
    //"models\\Lara_Croft\\Lara_Croft.obj"
    //"models\\monkey\\monkey.obj"
    //"models\\duck.dae"
    //"models\\acc\\PC_ShaoJun.psk"
    //"models\\acc\\PC_Orelov.psk"
    //"models\\karen\\Karen_Suit.dae"
    //"models\\witcher3\\triss1_w2mesh\\body_01_wa__triss.w2mesh"
    //"models\\witcher3\\triss1_w2mesh\\he_01_wa__triss.w2mesh"
    "models\\sponza\\sponza.obj"
    ;
const int IDM_FirstModel = 5000; // seems out of the way of anything we create in resource editor
HMENU g_modelMenu;
bool g_forceReload = false;

#define MAX_LOADSTRING 100

// Global Variables:
HINSTANCE hInst;                                // current instance
WCHAR szTitle[MAX_LOADSTRING];                  // The title bar text
WCHAR szWindowClass[MAX_LOADSTRING];            // the main window class name

// Forward declarations of functions included in this code module:
ATOM                MyRegisterClass(HINSTANCE hInstance);
BOOL                InitInstance(HINSTANCE, int, HWND&);
LRESULT CALLBACK    WndProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK    About(HWND, UINT, WPARAM, LPARAM);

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
        m_global.m_vector = DirectX::XMFLOAT3(0, 0.0f, -1);
        //m_global.m_vector = DirectX::XMFLOAT3(0.5f, 1.0f, -0.5f);
        m_global.m_isPoint = false;
        #endif

        #ifdef SKINANDBONES_REF_TEST
        m_global.m_vector = DirectX::XMFLOAT3(-1000.0f, 200.0f, 0);
        m_global.m_worldSpaceDirectional = true;
        #endif

        #ifdef TERRAIN_TEST
        m_global.m_vector = DirectX::XMFLOAT3(0.42f, 0.39f, 0.23f);
        m_global.m_worldSpaceDirectional = true;
        #endif

        m_global.m_colour = DirectX::XMFLOAT3(1.0f, 1.0f, 1.0f);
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
        DirectX::XMFLOAT3 ambientLight = DirectX::XMFLOAT3(ambient, ambient, ambient);

        #ifdef GLOBAL_POS_LIGHT
        #else
        m_global.SetName(m_global.m_isPoint ? "WorldPosLight" : (m_global.m_worldSpaceDirectional ? "WorldDirLight" : "ViewDirLight"));
        #endif

        viewLighting.SetGlobalLights(ambientLight, &m_global, 1);
    }

    const DirectX::XMFLOAT3& GetGlobalLightVector() const { return m_global.m_vector; }

private:
    Light m_global;
};

void SetDeferredLightsOnViewLighting(ViewLighting& viewLighting, Camera& camera, DirectX::XMVECTOR sceneCentre, float sceneRadius, const float dt)
{
    static float time = 0;

#if 1
    const size_t numDeferredLights = /*2;*/64;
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
        DirectX::XMVECTOR vec = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0, ringRadius));
        DirectX::XMMATRIX matrix = DirectX::XMMatrixRotationY(f + time);
        vec = DirectX::XMVector3Transform(vec, matrix);
        vec = DirectX::XMVectorAdd(vec, sceneCentre);
        vec = DirectX::XMVectorAdd(vec, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, sinf(f * ringYFreqMul) * ringYMagMul, 0)));

        DebugLocator::Queue(DirectX::XMMatrixTranslationFromVector(vec));

        float l = 1.0f;
        DirectX::XMStoreFloat3(&light->m_vector, vec);
        light->m_debugRenderflags = Light::DebugRenderFlags_Locator | Light::DebugRenderFlags_Radius;
        light->m_isPoint = /*(i % 2) == 0;*/true;
        light->m_radius = ringYMagMul;// 10.0f;
        light->m_colour = DirectX::XMFLOAT3(l, l, l);
        light->SetName("orbit");

        //Sphere::Queue(light->m_vector, light->m_radius, true); << outside View, won't work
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
        matSetup.m_genericFrag.m_matDiffuseColour = DirectX::XMFLOAT4(0.0f, 0.2f, 0.4f, 0);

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
            DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-half, -half, -half)),
            DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(+half, +half, +half)));

        m_scale = 100.0f;
    }

    ~SkySphere()
    {
        delete m_unitSphere;
    }

    void SetPos(const DirectX::XMVECTOR& pos)
    {
        DirectX::XMMATRIX matrix = DirectX::XMMatrixScaling(m_scale, m_scale, m_scale);
        matrix *= DirectX::XMMatrixTranslationFromVector(pos);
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
            DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-half, -half, -half)),
            DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(+half, +half, +half)));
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
        DirectX::XMFLOAT3 pos[] =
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

            SceneObject* object = scene.Import("models\\cube\\normal\\cube.fbx", params);
            object->SetCullAndFadeDistances(cullDist, fadeDist);

            DirectX::XMMATRIX matrix = DirectX::XMMatrixTranslationFromVector(DirectX::XMLoadFloat3(&pos[i]));
            object->SetLocalMatrix(matrix);
        }
    }

    void Update()
    {
    }
};
#endif

constexpr size_t SmoothFrames = 32;
struct SmoothTimer
{
    void Reset()
    {
        m_recentDT.reserve(SmoothFrames);
        m_recentDT.clear();
    }

    void Update(const float dt)
    {
        if (m_recentDT.size() == SmoothFrames)
            m_recentDT.erase(m_recentDT.begin());
        m_recentDT.push_back(dt);
    }

    float Get() const
    {
        float dt = 0;

        for (size_t i = 0; i < m_recentDT.size(); ++i)
            dt += m_recentDT[i];

        dt /= m_recentDT.size();

        return dt;
    }

    std::vector<float> m_recentDT;
};


int APIENTRY wWinMain(_In_ HINSTANCE hInstance,
                     _In_opt_ HINSTANCE hPrevInstance,
                     _In_ LPWSTR    lpCmdLine,
                     _In_ int       nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);

    // TODO: Place code here.

    // Initialize global strings
    int ok;
    ok = LoadStringW(hInstance, IDS_APP_TITLE, szTitle, MAX_LOADSTRING);    assert(ok);
    ok = LoadStringW(hInstance, IDC_RENDER, szWindowClass, MAX_LOADSTRING); assert(ok);

#ifdef VULKAN
    wcscat_s(szTitle, L" - Vulkan");
#else
    wcscat_s(szTitle, L" - DX11");
#endif

    MyRegisterClass(hInstance);

    // Perform application initialization:
    HWND hWnd;
    if (!InitInstance(hInstance, nCmdShow, hWnd))
    {
        return FALSE;
    }

    HACCEL hAccelTable = LoadAccelerators(hInstance, MAKEINTRESOURCE(IDC_RENDER));
    MSG msg;

    Input::Init(hWnd);
    FileSystem::Init();
    RenderDoc::Init();

    LightingConfig lightingConfig;
    #ifdef GLOBAL_POS_LIGHT
    lightingConfig.AddPointLight();
    #else
    lightingConfig.AddDirLight();
    #endif

    HMENU hMainMenu = GetMenu(hWnd);
    g_modelMenu = GetSubMenu(hMainMenu, 1); // nb. it needs to have any dummy child item to be a submenu
    
    for (size_t i = 0; i < ARRAY_SIZE(g_models); ++i)
    {
        AppendMenuA(g_modelMenu, MF_ENABLED, IDM_FirstModel + i, g_models[i]);
    }

    #ifdef TWEAK_ENABLED
    TweakWindow tweakWnd(hWnd, hInstance, nCmdShow);
    #endif
redo:
    Device device(hWnd, DisplayW, DisplayH, lightingConfig); // additional scope block to ensure device is destructed last
    {
        Camera camera;
        Camera::PerspectiveVars cameraPerspectiveVars;
        cameraPerspectiveVars.m_aspect = device.GetAspect();
        camera.SetPerspectiveVars(cameraPerspectiveVars);

        //
        View mainView;
        //#ifdef TERRAIN_TEST
        //mainView.SetViewName("MainView");
        //#endif

        PassChain mainScenePassChain(ResourceName("main"));
        device.RegisterAttachable(&mainScenePassChain);
        bool hasSkyBox = false;

#ifdef TERRAIN_TEST
        hasSkyBox = true;

        const int reflectionDownsample = 1;//2;
        SceneRendererPass* reflectionSceneRenderPass = new ForwardSceneRendererRenderPass("reflectionScene", DeviceRenderTargetFormat_ARGB_U8, reflectionDownsample, "reflectionDepth", hasSkyBox);
        mainScenePassChain.Setup_AddPass(reflectionSceneRenderPass);
#endif
#ifdef USE_DEFERRED_RENDERER
        SceneRendererPass* mainSceneRenderPass = new DeferredSceneRendererRenderPass("mainScene", DeviceRenderTargetFormat_ARGB_Float, 1, Pass::SubPassSetup::AttachmentNameDepth, hasSkyBox);
#else
        SceneRendererPass* mainSceneRenderPass = new ForwardSceneRendererRenderPass("mainScene", DeviceRenderTargetFormat_ARGB_Float, 1, Pass::SubPassSetup::AttachmentNameDepth, hasSkyBox);
#endif
        mainScenePassChain.Setup_AddPass(mainSceneRenderPass);

#ifdef TERRAIN_TEST
        WaterPass* waterPass = new WaterPass(&device);
        mainScenePassChain.Setup_AddPass(waterPass);
#endif

        DebugPass* debugPostProcess = new DebugPass;
        device.RegisterInitable(debugPostProcess);

        mainScenePassChain.Setup_AddPass(new ToneMapPass);
#ifdef USE_DEFERRED_RENDERER                                            // deferred renderer requirements:
        mainScenePassChain.Setup_AddPass(new ToonShaderPass(&device));  // needs diffuse and lighting output textures

    #ifdef USE_INTEL_SSAO
        bool enableIntelSSAO = true;
    #else
        bool enableIntelSSAO = false;
    #endif

        mainScenePassChain.Setup_AddPass(new ASSAOPass(enableIntelSSAO)); // currently, this does need normals, but ultimately it won't
        mainScenePassChain.Setup_AddPass(new SSAOPass(&device, !enableIntelSSAO));        // needs normals
#endif
        mainScenePassChain.Setup_AddPass(new BloomPass);
#ifdef TERRAIN_TEST
        GodRaysPass* godRaysPass = new GodRaysPass;
        mainScenePassChain.Setup_AddPass(godRaysPass);
#endif
        mainScenePassChain.Setup_AddPass(new ChromaticShiftPass);
#ifdef USE_TAA
        mainScenePassChain.Setup_AddPass(new TAAPass(&mainView));
#else
        mainScenePassChain.Setup_AddPass(new AntiAliasPass);
#endif
        mainScenePassChain.Setup_AddPass(debugPostProcess);
        mainScenePassChain.Setup_AddPass(new CopyPass); // TODO: can we remove this?

        {
            Timer timer;
            Log("Attach()\n");
            device.Attach();
            Log("done in %.02f seconds\n", timer.Update());
        }

        DefaultGlobalLights defaultGlobalLights;
        DummyTweakClass dummy;
#ifdef ENABLE_SCENE_OBJECT_CULLING
        Scene scene(new FrustumCulledSceneRenderer());
#else
        Scene scene(new ImmediateSceneRenderer());
#endif

        bool sceneHasLights = false; // TODO: improve on this

        #ifdef TWEAK_ENABLED
        //TweakSystem::Get().Dump();
        #endif

        CameraInput::Init();

#if defined(SKINANDBONES_REF_TEST)
        SceneObject* obj = scene.Import("models\\box.ms3d"); g_cameraZoom = 20.0f;
#elif defined(TERRAIN_TEST)
        LandscapeSceneObject* landscapeSceneObject = new LandscapeSceneObject(&device, "0011-emergent-landscapes-blur-reduced.jpg", "seamask-blur-reduced.tga", waterPass, godRaysPass);
        ReflectionView reflectionView(&device, lightingConfig);

        scene.AddObject(landscapeSceneObject);

        PlaceholderCullableObjects cullables(scene);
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
            loadFlags = ResourceParams::LoadFlags_NoLights; CameraInput::SetRot(DirectX::XMFLOAT3(-2.86f, 0, 0.38f)); CameraInput::SetZoom(1.56f); ambient = 0.01f;
        }
        else if (strstr(name, "bob.md5mesh"))
        {
            loadFlags = ResourceParams::LoadFlags_NoLights;
            CameraInput::SetZoom(50.0f); // << fudge: calculated bounding is wrong
        }
        else if (strstr(name, "ladybug"))
        {
            CameraInput::SetRot(DirectX::XMFLOAT3(-76.7601624f, 0, 6.80737782f)); 
            scale = 1.0f / 35.0f;//CameraInput::SetZoom(35.0f); << beware: adjusting the scale exposes bug in debug rendering lights
            sceneHasLights = true;
        }
        else if (strstr(name, "PC_ShaoJun") || strstr(name, "PC_Orelov"))
        {
            CameraInput::SetRot(DirectX::XMFLOAT3((float)-M_PI, 0, 0));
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
            CameraInput::SetRot(DirectX::XMFLOAT3(2.16f, 0, 0.17f));
            CameraInput::SetZoom(4.56f);
            sceneHasLights = true;
        }
        else if (strstr(name, "Alex.FBX"))
        {
            CameraInput::SetRot(DirectX::XMFLOAT3((float)-M_PI, 0, 0));
            scale = 1.0f / 60.0f;
            //CameraInput::SetZoom(30.0f);
            ambient = 0.3f;
        }
        else if (strstr(name, "sponza.obj"))
        {
            // TODO: set params.m_scale here, or something like that to avoid the hack in AssImpSceneLoader.cpp
            CameraInput::SetOrbitCamera(false);
            CameraInput::SetPos(DirectX::XMFLOAT3(/*8.66f, 2.85f, 0.49f*/0, 0, 0));
            CameraInput::SetRot(DirectX::XMFLOAT3((float)-M_PI, 0, 0));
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
        scene.Import(name, params);

        if (!strcmp(name, "models\\witcher3\\triss1_w2mesh\\body_01_wa__triss.w2mesh"))
        {
            // load some skin too
            // 1/4 = ?
            // 2 = bloody hands
            //scene.Import("models\\witcher3\\triss1_w2mesh\\t_04_wa__body_triss.w2mesh", params);

            // sleeves
            scene.Import("models\\witcher3\\triss1_w2mesh\\body_01_wa__triss_sleeve.w2mesh", params);

            // head
            scene.Import("models\\witcher3\\triss1_w2mesh\\h_01_wa__triss.w2mesh", params);

            // hair
            scene.Import("models\\witcher3\\triss1_w2mesh\\c_01_wa__triss.w2mesh", params);

            // eyes, mouth etc
            scene.Import("models\\witcher3\\triss1_w2mesh\\he_01_wa__triss.w2mesh", params);

            // chest and hands
            scene.Import("models\\witcher3\\triss1_w2mesh\\t_02_wa__body_triss.w2mesh", params);

            // necklace
            scene.Import("models\\witcher3\\triss1_w2mesh\\necklace_01_wa__triss.w2mesh", params);
        }
#endif
#endif

        if (!sceneHasLights)
            defaultGlobalLights.AddTweakables();

        Bounds sceneBounds = scene.CalcBounds();
        DirectX::XMVECTOR sceneCentre;
        float sceneRadius;

        if (sceneBounds.IsInitialised())
        {
            sceneCentre = sceneBounds.CalcCentre();
            sceneRadius = sceneBounds.CalcRadius();
        }
        else
        {
            sceneCentre = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0, 0));
            sceneRadius = 10.0f;
        }

        #if !defined(TERRAIN_TEST)
        SkySphere* skySphere = new SkySphere(&device);
        skySphere->SetPos(sceneCentre);
        scene.AddObject(skySphere);
        #endif

        #ifdef DEBUG_RENDER_UNIT_CUBE
        SceneObject* unitCube = new UnitCube();
        scene.AddObject(unitCube);
        #endif

        #if !defined(TERRAIN_TEST)
        if (orbitCamera) // otherwise we just muck up the position we set
            CameraInput::InitForScene(sceneCentre, sceneRadius);
        #endif

        #ifdef TERRAIN_TEST
            #ifdef TERRAIN_TEST_GOD_RAYS
            CameraInput::SetPos(DirectX::XMFLOAT3(/*2.01f, 0.37f, 0.88f*/-5.65f, 0.38f, 1.67f));
            #else
            CameraInput::SetPos(DirectX::XMFLOAT3(0, 1.0f, 0));
            #endif

            #ifdef TERRAIN_TEST_GOD_RAYS
            CameraInput::SetRot(DirectX::XMFLOAT3(/*0.78f, 0.0f, 0.02f*/7.55f, 0.0f, 0.12f));
            CameraInput::SetZoom(15.5f);
            CameraInput::NextCamera();
            #else

            #ifdef TERRAIN_TEST_WATER_EDGE
                CameraInput::SetOrbitCamera(false);
                CameraInput::SetPos(DirectX::XMFLOAT3(-9.48f, 0.57f, -0.29f));
                CameraInput::SetRot(DirectX::XMFLOAT3(-4.73f, 0, 0.09f));
            #else
                CameraInput::SetRot(DirectX::XMFLOAT3(0.06f, 0, 0.67f));
                CameraInput::SetZoom(15.5f);
            #endif

            #endif

            CameraInput::SetupForTerrain();
        #endif

        // create the timer after all the loading has happened
        Timer timer;

        // Main message loop:
        bool quit = false;
        bool queueRedo = false;
        float lastPresentTime = 0;
        SmoothTimer dtSmoother;
        while (!quit)
        {
            Input::PreMessageLoopUpdate();

            while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE) && !quit)
            {
                if (!TranslateAccelerator(msg.hwnd, hAccelTable, &msg))
                {
                    if (msg.message == WM_QUIT)
                        quit = true;

                    TranslateMessage(&msg);
                    DispatchMessage(&msg);
                }
            }

            if (quit)
                break; // quit, or we'll recreate swap chain which crashes dx. TODO: ultimately, remove quitRedo and just 'break'

            float dt = timer.Update();

            Input::Update(dt);

            CameraInput::Update(&device, &camera, dt);

            #ifdef TERRAIN_TEST
            // during scene update, we'll call LandscapeSceneObject::Update()
            // (confusingly?) this will call WaterPass::LandscapeUpdate()
            // which uses ReflectionView::Water_GetVars() to read g_ReflectionView->m_camera().
            // so we need to update ReflectionView's camera before Scene::Update()
            reflectionView.UpdateCameraFrom(&camera);
            #endif

            // setup a default set of lights
            // these will then be overriden by Scene::Update() if any SceneObjectLights are in the Scene
            ViewLighting viewLighting;
            defaultGlobalLights.SetOnViewLighting(viewLighting);
#if 0
            if (dummy.m_debugDeferredLights)
                SetDeferredLightsOnViewLighting(viewLighting, camera, sceneCentre, sceneRadius, dt);
#elif defined(USE_DEFERRED_RENDERER)
            DeferredSceneRendererRenderPass* deferred = (static_cast<DeferredSceneRendererRenderPass*>(mainSceneRenderPass));
            SetDeferredLightsOnViewLighting(viewLighting, camera, sceneCentre, sceneRadius, dt);
#endif

            scene.Update(dt);

            #ifdef TERRAIN_TEST
            cullables.Update();
            landscapeSceneObject->Update(dt, defaultGlobalLights.GetGlobalLightVector()); // TODO: this shouldn't exist!
            #endif

            #ifdef SKINANDBONES_REF_TEST
            DirectX::XMMATRIX objRot = DirectX::XMMatrixRotationRollPitchYaw(0.5f, 0, 0.5f);
            obj->SetLocalMatrix(objRot);
            #endif

            #ifdef TWEAK_ENABLED
            TweakSystem::Get().Poll();
            #endif

            dtSmoother.Update(dt);
            dt = dtSmoother.Get();
            debugPostProcess->SetStats(dt, lastPresentTime); // render stats

            PassTimingVector timings;
            device.PopulatePassTimings(timings); // on vulkan this information is actually updated after BeginFrame(), but a little latency seems ok
            debugPostProcess->SetPassTimings(timings);

			device.BeginFrame();

            scene.ApplySceneLightsToViewLighting(device.GetLightingConfig(), viewLighting);

            #ifdef TERRAIN_TEST
            reflectionSceneRenderPass->Configure(&reflectionView, &camera, &scene, &viewLighting);
            #endif

            mainSceneRenderPass->Configure(&mainView, &camera, &scene, &viewLighting);

            // we need a Pass, but if we wrap the pass inside the View
            // - you're forced to use Views, which wasn't the design i wanted
            // - you can't add you own debug rendering
            mainScenePassChain.Begin(&device);
            {
                //mainView.Render(&device, &camera, scene, viewLighting);

                // debug rendering moved to DebugPostProcess
            }
            mainScenePassChain.PostProcessAndEnd(&device);

			// present
            Timer presentTime;
            device.Present(quit);
            lastPresentTime = presentTime.Update(); // TODO: i think there are other contributing delays

            #ifdef TERRAIN_TEST
            //device.PopDebugEvent();
            #endif

            if (/*GetAsyncKeyState('R') || */dummy.m_needsReload || g_forceReload)
            {
                dummy.m_needsReload = false;
                g_forceReload = false;

                quit = true;
                queueRedo = true;
            }

            camera.EndFrame();
        }

        device.Detach();
        device.UnregisterInitable(debugPostProcess);

        if (queueRedo)
            goto redo;
    }

    Input::Done();

    return (int) msg.wParam;
}

//
//  FUNCTION: MyRegisterClass()
//
//  PURPOSE: Registers the window class.
//
ATOM MyRegisterClass(HINSTANCE hInstance)
{
    WNDCLASSEXW wcex;

    wcex.cbSize = sizeof(WNDCLASSEX);

    wcex.style          = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc    = WndProc;
    wcex.cbClsExtra     = 0;
    wcex.cbWndExtra     = 0;
    wcex.hInstance      = hInstance;
    wcex.hIcon          = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_RENDER));
    wcex.hCursor        = LoadCursor(nullptr, IDC_ARROW);
    wcex.hbrBackground  = (HBRUSH)(COLOR_WINDOW+1);
    wcex.lpszMenuName   = MAKEINTRESOURCEW(IDC_RENDER);
    wcex.lpszClassName  = szWindowClass;
    wcex.hIconSm        = LoadIcon(wcex.hInstance, MAKEINTRESOURCE(IDI_SMALL));

    return RegisterClassExW(&wcex);
}

//
//   FUNCTION: InitInstance(HINSTANCE, int)
//
//   PURPOSE: Saves instance handle and creates main window
//
//   COMMENTS:
//
//        In this function, we save the instance handle in a global variable and
//        create and display the main program window.
//
BOOL InitInstance(HINSTANCE hInstance, int nCmdShow, HWND& hWnd)
{
    hInst = hInstance; // Store instance handle in our global variable

    RECT rect = { 0, 0, DisplayW, DisplayH };
    AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, TRUE);

    int windowW = rect.right - rect.left;
    int windowH = rect.bottom - rect.top;

    hWnd = CreateWindowW(
        szWindowClass, 
        szTitle, 
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, 
        CW_USEDEFAULT,
        windowW,
        windowH,
        nullptr, nullptr, hInstance, nullptr);

    if (!hWnd)
    {
        return FALSE;
    }

    ShowWindow(hWnd, nCmdShow);
    UpdateWindow(hWnd);

    return TRUE;
}

//
//  FUNCTION: WndProc(HWND, UINT, WPARAM, LPARAM)
//
//  PURPOSE:  Processes messages for the main window.
//
//  WM_COMMAND  - process the application menu
//  WM_PAINT    - Paint the main window
//  WM_DESTROY  - post a quit message and return
//
//
LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_CREATE:
        Input::WM_Create(hWnd);
        break;
    case WM_COMMAND:
        {
            int wmId = LOWORD(wParam);
            // Parse the menu selections:
            switch (wmId)
            {
            case IDM_ABOUT:
                DialogBox(hInst, MAKEINTRESOURCE(IDD_ABOUTBOX), hWnd, About);
                break;
            case IDM_TWEAK:
                TweakWindow::Get()->ToggleShow();
                break;
            case IDM_EXIT:
                DestroyWindow(hWnd);
                break;
            default:
                if (wmId >= IDM_FirstModel && wmId < IDM_FirstModel + ARRAY_SIZE(g_models))
                {
                    MENUITEMINFO itemInfo = { sizeof(MENUITEMINFO) };

                    if (GetMenuItemInfo(g_modelMenu, wmId, FALSE, &itemInfo))
                    {
                        g_forceModel = g_models[wmId - IDM_FirstModel];
                        g_forceReload = true;
                    }
                }

                return DefWindowProc(hWnd, message, wParam, lParam);
            }
        }
        break;
    case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            // TODO: Add any drawing code that uses hdc here...
            EndPaint(hWnd, &ps);
        }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    #ifdef TWEAK_ENABLED
    case WM_MOVE:
        {
            TweakWindow* tweakWnd = TweakWindow::Get();
            if (tweakWnd)
            {
                WORD X = LOWORD(lParam);
                WORD Y = HIWORD(lParam);

                tweakWnd->MainWnd_Move(hWnd, X, Y);
            }
        }
        return DefWindowProc(hWnd, message, wParam, lParam);
    case WM_ACTIVATE:
        if (wParam == WA_ACTIVE)
        {
            TweakWindow* tweakWnd = TweakWindow::Get();
            if (tweakWnd)
            {
                tweakWnd->ReShowNoActivate();
            }
        }
        return DefWindowProc(hWnd, message, wParam, lParam);
    #endif
    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }
    return 0;
}

// Message handler for about box.
INT_PTR CALLBACK About(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(lParam);
    switch (message)
    {
    case WM_INITDIALOG:
        return (INT_PTR)TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(hDlg, LOWORD(wParam));
            return (INT_PTR)TRUE;
        }
        break;
    }
    return (INT_PTR)FALSE;
}
