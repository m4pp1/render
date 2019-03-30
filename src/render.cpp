// render.cpp : Defines the entry point for the application.
//

#include "stdafx.h"
#include "render.h"

#include "System/FileSystem.h"
#include "System/Input.h"
#include "System/Timer.h"
#include "RenderAPI/Device.h"
#include "Renderer/Scene/Scene.h"
#include "Renderer/Scene/Renderer/ImmediateSceneRenderer.h"
#include "Renderer/Scene/Renderer/FrustumCulledSceneRenderer.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "Renderer/Camera/CameraInput.h"
#include "Tweak/Tweak.h"
#include "Tweak/TweakSystem/TweakSystem.h"
#include "Tweak/TweakWindow/TweakWindow.h"
#include "RenderAPI/Core/DebugUtil/Locators.h"
#include "System/Log.h"
#include "RenderAPI/Core/DebugUtil/Sphere.h"
#include "RenderAPI/Core/DebugUtil/Text.h"
#include "RenderAPI/Core/Light/Light.h"
#include "Renderer/Resources/Resources.h"
#include "Renderer/Landscape/LandscapeSceneObject.h"
#include "Renderer/Landscape/Water.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "Renderer/Feature/DeferredLighting.h"
#include "Renderer/View/View.h"
#include "Renderer/View/ViewLighting.h"
#include "Renderer/View/ReflectionView.h"
#include "RenderAPI/Core/PostProcess/PassChain.h"

// postproc include
#include "RenderAPI/Core/PostProcess/PostProcess.h"
#include "RenderAPI/Base/Pass/RenderPass.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"

#include <math.h>

const int DisplayW = 1024;
const int DisplayH = 768;
float ambient = 0.2f;

//#define GLOBAL_POS_LIGHT
//#define SKINANDBONES_REF_TEST
#define TERRAIN_TEST
//#define TERRAIN_TEST_GOD_RAYS
#define TERRAIN_TEST_WATER_EDGE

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
};
const char* g_forceModel = 
    //"models\\cube\\normal\\cube.fbx"
    //"models\\ladybug\\a\\ladybug.fbx"
    //"models\\Lara_Croft\\Lara_Croft.obj"
    //"models\\monkey\\monkey.obj"
    //"models\\duck.dae"
    //"models\\acc\\PC_ShaoJun.psk"
    "models\\acc\\PC_Orelov.psk"
    //"models\\witcher3\\triss1_w2mesh\\body_01_wa__triss.w2mesh"
    //"models\\witcher3\\triss1_w2mesh\\he_01_wa__triss.w2mesh"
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

    void Set(Device& device, ViewLighting& viewLighting)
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

void SetDeferredLights(ViewLighting& viewLighting, Camera& camera, DirectX::XMVECTOR sceneCentre, float sceneRadius, const float dt)
{
    static float time = 0;

#if 1
    const size_t numDeferredLights = /*2;*/64;
    const float ringRadius = sceneRadius * 0.16f;//20.0f;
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

        Locators::Queue(DirectX::XMMatrixTranslationFromVector(vec));

        DirectX::XMStoreFloat3(&light->m_vector, vec);
        light->m_debugRenderflags = Light::DebugRenderFlags_Locator;
        light->m_isPoint = /*(i % 2) == 0;*/true;
        light->m_radius = ringYMagMul;// 10.0f;
        light->m_colour = DirectX::XMFLOAT3(1, 1, 1);
        light->SetName("orbit");

        //Sphere::Queue(light->m_vector, light->m_radius, true);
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
        , m_debugDeferredLights(false)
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


// ref: FullScreenEffect.cpp, Mesh.cpp, PSKLoader.cpp
// TODO: per RenderPass, we shouldn't really be aware of swapIndex
class CopyPostProcess : public PostProcess
{
public:
    CopyPostProcess() : PostProcess("copy") {}

protected:
    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
    {
        PassSetup passSetup(templateData, "copy");
        passSetup.AddColourInput(PassSetup::AttachmentNameSource);
        passSetup.AddColourOutput("copyTarget");
        passSetup.SetVertShader("CopyVertex.hlsl");
        passSetup.SetFragShader("CopyPixel.hlsl");
        passSetup.SetIsResult();
        passSetups.push_back(passSetup);
    }
};

class BloomPostProcess : public PostProcess
{
public:
    BloomPostProcess()
        : PostProcess("Bloom")
    {
        for (size_t pass = 0; pass < num_BlurPass; ++pass)
        {
            m_blurVertUB[pass].Init(&m_blurVertCB[pass], sizeof(m_blurVertCB[pass]));
            m_blurFragUB[pass].Init(&m_blurFragCB[pass], sizeof(m_blurFragCB[pass]));
        }

        RegisterRangedFloat("PostProc.Bloom.Value", m_blurFragCB[BlurPass_V].m_multiplier, 0, 2);
    }

protected:
    static const int downScale = 4;

    // TODO: could use a mono texture
    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
    {
        unsigned int width  = templateData.m_width  / downScale;
        unsigned int height = templateData.m_height / downScale;

        const char* reduceTarget = "reduce";
        const char* hBlurTarget = "hblur";
        const char* vBlurTarget = "vblur";

        {
            PassSetup reduce(templateData, "reduce");
            reduce.AddColourInput(PassSetup::AttachmentNameSource);
            reduce.AddColourOutput(reduceTarget, DeviceRenderTargetFormat_ARGB_U8/*, DeviceRenderTargetFormat_DefaultMonoTarget*/);
            reduce.SetVertShader("CopyVertex.hlsl");
            reduce.SetFragShader("CopyPixel.hlsl");
            reduce.SetSize(width, height);
            passSetups.push_back(reduce);
        }

        {
            PassSetup hBlur(templateData, "hblur");
            hBlur.AddColourInput(reduceTarget);
            hBlur.AddColourOutput(hBlurTarget, DeviceRenderTargetFormat_R_Float); // mono doesn't work, we'd need add to add all channels: define COPY_RRR
            hBlur.SetVertShader("BlurVertex.hlsl", &m_blurVertUB[BlurPass_H]);
            hBlur.SetFragShader("BlurPixel.hlsl", &m_blurFragUB[BlurPass_H]);
            hBlur.SetSize(width, height);
            passSetups.push_back(hBlur);
        }

        {
            PassSetup vBlur(templateData, "vblur");
            vBlur.AddColourInput(hBlurTarget);
            vBlur.AddColourOutput(vBlurTarget, DeviceRenderTargetFormat_R_Float/*, DeviceRenderTargetFormat_DefaultMonoTarget*/);
            vBlur.SetVertShader("BlurVertex.hlsl", &m_blurVertUB[BlurPass_V]);
            vBlur.SetFragShader("BlurPixel.hlsl", &m_blurFragUB[BlurPass_V]);
            vBlur.SetSize(width, height);
            passSetups.push_back(vBlur);
        }

        {
            PassSetup resolve(templateData, "add");
            resolve.AddColourInput(vBlurTarget);
            resolve.AddColourOutput(PassSetup::AttachmentNameSource);
            resolve.SetOutputBlend(BlendMode_Add);
            resolve.SetVertShader("CopyVertex.hlsl");
            resolve.SetFragShader("CopyPixel.hlsl", nullptr, "COPY_RRR");
            resolve.SetIsResult();
            passSetups.push_back(resolve);
        }
    }

    void Update(const TemplateData& templateData)
    {
        unsigned int width = templateData.m_width / downScale;
        unsigned int height = templateData.m_height / downScale;

        // this uses output width (per original shader), you'd think it should use input width?
        m_blurVertCB[BlurPass_H].m_pixelSize.x = 1.0f * (1.0f / width);
        m_blurVertCB[BlurPass_H].m_pixelSize.y = 0.0f * (1.0f / height);
        m_blurFragCB[BlurPass_H].m_multiplier = 1.0f;
        m_blurFragCB[BlurPass_H].m_mask = DirectX::XMFLOAT3(1, 1, 1);

        m_blurVertCB[BlurPass_V].m_pixelSize.x = 0.0f * (1.0f / width);
        m_blurVertCB[BlurPass_V].m_pixelSize.y = 1.0f * (1.0f / height);
        m_blurFragCB[BlurPass_V].m_multiplier = 0.35f;
        m_blurFragCB[BlurPass_V].m_mask = DirectX::XMFLOAT3(1, 1, 1);//DirectX::XMFLOAT3(1, 0, 0);

        // TODO: probably caller should call us once when it gathers samples to
        for (size_t pass = 0; pass < num_BlurPass; ++pass)
        {
            m_blurVertUB[pass].m_dirty = true;
            m_blurFragUB[pass].m_dirty = true;
        }
    }

    struct BlurVertConstantBuffer
    {
        DirectX::XMFLOAT2   m_pixelSize;
    };

    struct BlurFragConstantBuffer
    {
        DirectX::XMFLOAT3   m_mask; // hack. on the second pass, i think reading from a .r only texture will give .gb=0. i need to fake this << TODO: redundant, kill me
        float               m_multiplier;
    };
    
    enum BlurPass
    {
        BlurPass_H,
        BlurPass_V,

        num_BlurPass
    };

    BlurVertConstantBuffer m_blurVertCB[num_BlurPass];
    BlurFragConstantBuffer m_blurFragCB[num_BlurPass];

    UniformData m_blurVertUB[num_BlurPass];
    UniformData m_blurFragUB[num_BlurPass];
};

class SceneRenderPostProcess : public PostProcess
{
public:
    SceneRenderPostProcess(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName)
        : PostProcess(sceneName)
        , m_format(format)
        , m_downscale(downscale)
        , m_depthName(depthName)
    {
    }

    // there's really no need for all of these to be dynamic, 
    // but since viewLighting is i figured they all might as well be
    // likely most of this can be const'ed
    void Configure(View* view, Camera* camera, Scene* scene, ViewLighting* viewLighting)
    {
        m_view = view;
        m_camera = camera;
        m_scene = scene;
        m_viewLighting = viewLighting;
    }

protected:
    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
    {
        PassSetup mainPassSetup(templateData, GetName());
        mainPassSetup.AddColourOutput(GetName());
        mainPassSetup.AddDepthOutput(m_depthName);
        mainPassSetup.SetRenderCallback(0);
        mainPassSetup.SetIsMainPass();
        mainPassSetup.SetIsResult();
        mainPassSetup.SetDoesNotWriteAllPixels(); // unless we have a working skybox, can't guarantee we write all pixels
        mainPassSetup.ReduceSize(m_downscale);
        passSetups.push_back(mainPassSetup);
    }

    void Render(Device* device, const int callbackID)
    {
        m_view->Render(device, m_camera, *m_scene, *m_viewLighting);
    }

private:
    View* m_view;
    Camera* m_camera;
    Scene* m_scene;
    ViewLighting* m_viewLighting;
    DeviceRenderTargetFormat m_format;
    int m_downscale;
    const char* m_depthName;
};

class DebugPostProcess : public PostProcess
{
public:
    DebugPostProcess()
        : PostProcess("debug")
    {
    }

protected:
    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
    {
        PassSetup passSetup(templateData, "debug");
        passSetup.AddColourOutput(PassSetup::AttachmentNameSource);
        passSetup.SetRenderCallback(0);
        passSetup.SetIsResult();
        passSetups.push_back(passSetup);
    }

    void Render(Device* device, const int callbackID)
    {
        #if 0
        DirectX::XMMATRIX matrix = DirectX::XMMatrixTranslationFromVector(sceneCentre);
        Locators::Queue(matrix);
        #endif

        //Sphere::Queue(sceneCentre, 20.0f, true); // test sphere

        CameraInput::DebugRender(device);

        device->DebugRender();
    }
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
    LoadStringW(hInstance, IDS_APP_TITLE, szTitle, MAX_LOADSTRING);
    LoadStringW(hInstance, IDC_RENDER, szWindowClass, MAX_LOADSTRING);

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
        PassChain mainScenePassChain(ResourceName("main"), true);

#ifdef TERRAIN_TEST
        SceneRenderPostProcess* reflectionSceneRenderPass = new SceneRenderPostProcess("reflectionScene", DeviceRenderTargetFormat_ARGB_U8, 2, "reflectionDepth");
        mainScenePassChain.Setup_AddPostProcess(reflectionSceneRenderPass);
#endif
        SceneRenderPostProcess* mainSceneRenderPass = new SceneRenderPostProcess("mainScene", DeviceRenderTargetFormat_ARGB_Float, 1, PostProcess::PassSetup::AttachmentNameDepth);
        mainScenePassChain.Setup_AddPostProcess(mainSceneRenderPass);

#ifdef TERRAIN_TEST
        WaterPostProcess* waterPostProcess = new WaterPostProcess(&device);
        mainScenePassChain.Setup_AddPostProcess(waterPostProcess);
#endif

        mainScenePassChain.Setup_AddPostProcess(new BloomPostProcess);
        mainScenePassChain.Setup_AddPostProcess(new DebugPostProcess);
        mainScenePassChain.Setup_AddPostProcess(new CopyPostProcess); // TODO: can we remove this?

        device.Attach();

        DefaultGlobalLights defaultGlobalLights;
        DummyTweakClass dummy;
        //Scene scene(new ImmediateSceneRenderer());
        Scene scene(new FrustumCulledSceneRenderer());

        bool sceneHasLights = false; // TODO: improve on this

        #ifdef TWEAK_ENABLED
        //TweakSystem::Get().Dump();
        #endif

        CameraInput::Init();

#if defined(SKINANDBONES_REF_TEST)
        SceneObject* obj = scene.Import("models\\box.ms3d"); g_cameraZoom = 20.0f;
#elif defined(TERRAIN_TEST)
        LandscapeSceneObject* landscapeSceneObject = new LandscapeSceneObject(&device, "0011-emergent-landscapes-blur.jpg", "seamask-blur.tga", waterPostProcess);
        ReflectionView reflectionView(&device, lightingConfig);

        scene.AddObject(landscapeSceneObject);

        PlaceholderCullableObjects cullables(scene);

        device.HACK_EnableGodRays(true);
#else
        device.HACK_SetToneMapLumContrib(0);
        ambient = 0.2f;

        const char* name = g_forceModel ? g_forceModel : g_models[0];
        int loadFlags = 0;

        if (strstr(name, "duck"))
        {
            loadFlags = ResourceParams::LoadFlags_NoLights; CameraInput::SetRot(DirectX::XMFLOAT3(-2.86f, 0, 0.38f)); CameraInput::SetZoom(1.56f); ambient = 0.01f;
        }
        else if (strstr(name, "bob.md5mesh"))
        {
            loadFlags = ResourceParams::LoadFlags_NoLights; CameraInput::SetZoom(50.0f);
        }
        else if (strstr(name, "ladybug"))
        {
            CameraInput::SetRot(DirectX::XMFLOAT3(-76.7601624f, 0, 6.80737782f)); CameraInput::SetZoom(35.0f);
            sceneHasLights = true;
        }
        else if (strstr(name, "Karen_Suit.dae"))
        {
            CameraInput::SetZoom(1.0f);
        }
        else if (strstr(name, "PC_ShaoJun") || strstr(name, "PC_Orelov"))
        {
            CameraInput::SetRot(DirectX::XMFLOAT3((float)-M_PI, 0, 0));
            CameraInput::SetZoom(37.5f);
            //sceneHasLights = true;
            if (strstr(name, "PC_ShaoJun"))
                ambient = 0.3f;
        }
        else if (strstr(name, "Document1.dae"))
        {
            CameraInput::SetRot(DirectX::XMFLOAT3(2.16f, 0, 0.17f));
            CameraInput::SetZoom(4.56f);
            sceneHasLights = true;
        }
        else if (strstr(name, "Alex.FBX"))
        {
            CameraInput::SetRot(DirectX::XMFLOAT3((float)-M_PI, 0, 0));
            CameraInput::SetZoom(30.0f);
            ambient = 0.3f;
        }

#if defined(VULKAN) && 0
		// VULKAN_TODO: load something once we're ticking
#else
        ResourceParams params;
        params.SetFlags(loadFlags);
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

        CameraInput::InitForScene(sceneCentre, sceneRadius);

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

        Camera camera;
        Camera::PerspectiveVars cameraPerspectiveVars;
        cameraPerspectiveVars.m_aspect = device.GetAspect();
        camera.SetPerspectiveVars(cameraPerspectiveVars);

        //
        View mainView;
        #ifdef TERRAIN_TEST
        mainView.SetViewName("MainView");
        #endif

        // create the timer after all the loading has happened
        Timer timer;

        // Main message loop:
        bool quit = false;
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

            float dt = timer.Update();
            dt = std::min(dt, 1.0f / 60.0f); // clamp maximum timestep to 30fps. largely for debugging

            Input::Update(dt);

            #ifdef DEBUG_ALLOW_SHADER_REBUILD
            static bool lastRebuild = false;
            bool rebuild = (Input::Pressed('R') && Input::Held(VK_CONTROL));
            if (rebuild && !lastRebuild)
            {
                device.RebuildAllShaders();
                #if defined(TERRAIN_TEST)
                landscapeSceneObject->RebuildAllShaders(&device);
                #endif
            }
            lastRebuild = rebuild;
            #endif

            CameraInput::Update(&device, &camera, dt);

            #ifdef TERRAIN_TEST
            // during scene update, we'll call LandscapeSceneObject::Update()
            // (confusingly?) this will call WaterPostProcess::LandscapeUpdate()
            // which uses ReflectionView::Water_GetVars() to read g_ReflectionView->m_camera().
            // so we need to update ReflectionView's camera before Scene::Update()
            reflectionView.UpdateCameraFrom(&camera);
            #endif

            ViewLighting viewLighting;
            defaultGlobalLights.Set(device, viewLighting); // setup a default set of lights, which can then be overriden by Scene::Update()
            if (dummy.m_debugDeferredLights)
                SetDeferredLights(viewLighting, camera, sceneCentre, sceneRadius, dt);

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

			device.BeginFrame();

            #ifdef TERRAIN_TEST
            reflectionSceneRenderPass->Configure(&reflectionView, &camera, &scene, &viewLighting);
            #endif

            mainSceneRenderPass->Configure(&mainView, &camera, &scene, &viewLighting);

            // we need a Pass, but if we wrap the pass inside the View
            // - you're forced to use Views, which wasn't the design i wanted
            // - you can't add you own debug rendering
            mainScenePassChain.UpdateUniformBuffers(&device);
            mainScenePassChain.Begin(&device);
            {
                //mainView.Render(&device, &camera, scene, viewLighting);

                // debug rendering moved to DebugPostProcess
            }
            mainScenePassChain.PostProcessAndEnd(&device);

			// apply postprocessing, then present
			device.Present(quit);

            #ifdef TERRAIN_TEST
            //device.PopDebugEvent();
            #endif

            if (/*GetAsyncKeyState('R') || */dummy.m_needsReload || g_forceReload)
            {
                dummy.m_needsReload = false;
                g_forceReload = false;

                goto redo;
            }
        }

        device.Detach();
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
