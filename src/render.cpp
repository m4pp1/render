// render.cpp : Defines the entry point for the application.
//

#include "stdafx.h"
#include "render.h"

#include "FileSystem.h"
#include "Device.h"
#include "Scene.h"
#include "Camera.h"
#include "Tweak/Tweak.h"
#include "Tweak/TweakSystem/TweakSystem.h"
#include "Tweak/TweakWindow/TweakWindow.h"
#include "DebugUtil/Locators.h"
#include "DebugUtil/Log.h"
#include "DebugUtil/Sphere.h"
#include "DebugUtil/Text.h"
#include "Light/Light.h"
#include "Resources/Resources.h"
#include "Landscape/Landscape.h"

#include <math.h>
#include <windowsx.h>

const int DisplayW = 1024;
const int DisplayH = 768;
float ambient = 0.2f;

//#define GLOBAL_POS_LIGHT
//#define SKINANDBONES_REF_TEST
#define TERRAIN_TEST

const char* g_models[] =
{
    "models\\duck.dae",
    "models\\teapots.dae",
    "models\\hierarchy.lwo",
    "models\\kwxport_test_vcolors.dae",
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
};
const char* g_forceModel = "models\\Olga Segova\\olga.obj";
const int IDM_FirstModel = 5000; // seems out of the way of anything we create in resource editor
HMENU g_modelMenu;
bool g_forceReload = false;

#define MAX_LOADSTRING 100

// Global Variables:
HINSTANCE hInst;                                // current instance
WCHAR szTitle[MAX_LOADSTRING];                  // The title bar text
WCHAR szWindowClass[MAX_LOADSTRING];            // the main window class name

float CameraMoveSpeed = 0.05f;//1.0f;
float CameraRotateSpeed = ((float)M_PI * 2.0f) / 60.0f;
float MouseSpeedMultiplier = 0.1f;

//#define ORBIT_CAMERA

#ifdef ORBIT_CAMERA
DirectX::XMFLOAT3   g_cameraRot(0, 0, 0);
float               g_cameraZoom = 0;
#else
DirectX::XMFLOAT3 g_cameraPos(0, 0, -300);
DirectX::XMFLOAT3 g_cameraRot(0, 0, 0);
DirectX::XMFLOAT3 g_cameraLook(0, 0, 1);
DirectX::XMFLOAT3 g_cameraRight(1, 0, 0);
#endif

BOOL g_keyStates[256] = { 0 };
INT g_mouseMoveX = 0, g_mouseMoveY = 0, g_mouseZoom = 0, g_mouseButtons = 0;
const INT MouseL = 1;
const INT MouseR = 2;

// Forward declarations of functions included in this code module:
ATOM                MyRegisterClass(HINSTANCE hInstance);
BOOL                InitInstance(HINSTANCE, int, HWND&);
LRESULT CALLBACK    WndProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK    About(HWND, UINT, WPARAM, LPARAM);

class Timer
{
public:
    Timer()
    {
        QueryPerformanceFrequency(&m_frequency);
        QueryPerformanceCounter(&m_last);
    }

    float Update()
    {
        LARGE_INTEGER curr;
        QueryPerformanceCounter(&curr);

        LARGE_INTEGER elapsed;
        elapsed.QuadPart = curr.QuadPart - m_last.QuadPart;

        // update last
        m_last = curr;

        // per sample code in https://msdn.microsoft.com/en-us/library/windows/desktop/dn553408(v=vs.85).aspx
        elapsed.QuadPart *= 1000000;
        elapsed.QuadPart /= m_frequency.QuadPart;

        // get time in microseconds (us)
        double microSeconds = (double)elapsed.QuadPart;

        // convert to seconds
        return float(microSeconds / 1000000.0);
    }

private:
    LARGE_INTEGER m_last;
    LARGE_INTEGER m_frequency;
};

// Direct input stub
#define DIRECTINPUT_VERSION 0x0800

#include <dinput.h>
#include <dinputd.h>

#pragma comment(lib, "dinput8.lib")

#define SAFE_DELETE(p)  { if(p) { delete (p);     (p)=nullptr; } }
#define SAFE_RELEASE(p) { if(p) { (p)->Release(); (p)=nullptr; } }
bool                    g_bFilterOutXinputDevices = false;

class DInput
{
public:
    DInput(HWND hMainWnd)
    {
        HRESULT hRes = Create(hMainWnd);
    }
    ~DInput()
    {
        SAFE_RELEASE(g_pJoystick);
        SAFE_RELEASE(g_pDI);
    }

    void Update(float& lx, float& ly, float &rx, float& ry)
    {
        DIJOYSTATE2 state;
        HRESULT hr = InternalUpdate(state);

        lx = ly = rx = 0;

        if (hr == S_OK)
        {
            DeadZone(state.lX);
            DeadZone(state.lY);
            DeadZone(state.lRx);
            DeadZone(state.lRy);

            lx = float(state.lX) / 1000.0f;
            ly = float(state.lY) / 1000.0f;
            rx = float(state.lRx) / 1000.0f;
            ry = float(state.lRy) / 1000.0f;

            #if 0
            Log("lX:%d, lY:%d lRx:%d lRy:%d\n", state.lX, state.lY, state.lRx, state.lRy);
            Log("%.04f, %.04f %.04f %.04f\n", lx, ly, rx, ry);
            #endif
        }
    }

    void DeadZone(LONG& l)
    {
        if (abs(l) < 100)
            l = 0;

        // first frame crap?
        if (abs(l) > 1000.0f)
            l = 0;
    }

private:
    HRESULT Create(HWND hWnd)
    {
        HRESULT hr;

        // Register with the DirectInput subsystem and get a pointer
        // to a IDirectInput interface we can use.
        // Create a DInput object
        if (FAILED(hr = DirectInput8Create(GetModuleHandle(nullptr), DIRECTINPUT_VERSION,
            IID_IDirectInput8, (VOID**)&g_pDI, nullptr)))
            return hr;
        
        //if (g_bFilterOutXinputDevices)
        //    SetupForIsXInputDevice();

        DIJOYCONFIG PreferredJoyCfg = { 0 };
        DI_ENUM_CONTEXT enumContext;
        enumContext.pPreferredJoyCfg = &PreferredJoyCfg;
        enumContext.bPreferredJoyCfgValid = false;

        IDirectInputJoyConfig8* pJoyConfig = nullptr;
        if (FAILED(hr = g_pDI->QueryInterface(IID_IDirectInputJoyConfig8, (void**)&pJoyConfig)))
            return hr;

        PreferredJoyCfg.dwSize = sizeof(PreferredJoyCfg);
        if (SUCCEEDED(pJoyConfig->GetConfig(0, &PreferredJoyCfg, DIJC_GUIDINSTANCE))) // This function is expected to fail if no joystick is attached
            enumContext.bPreferredJoyCfgValid = true;
        SAFE_RELEASE(pJoyConfig);

        // Look for a simple joystick we can use for this sample program.
        if (FAILED(hr = g_pDI->EnumDevices(DI8DEVCLASS_GAMECTRL,
            EnumJoysticksCallback,
            &enumContext, DIEDFL_ATTACHEDONLY)))
            return hr;

        //if (g_bFilterOutXinputDevices)
        //    CleanupForIsXInputDevice();

        // Make sure we got a joystick
        if (!g_pJoystick)
        {
            MessageBox(nullptr, TEXT("Joystick not found. The sample will now exit."),
                TEXT("DirectInput Sample"),
                MB_ICONERROR | MB_OK);
            //EndDialog(hDlg, 0);
            return S_OK;
        }

        // Set the data format to "simple joystick" - a predefined data format 
        //
        // A data format specifies which controls on a device we are interested in,
        // and how they should be reported. This tells DInput that we will be
        // passing a DIJOYSTATE2 structure to IDirectInputDevice::GetDeviceState().
        if (FAILED(hr = g_pJoystick->SetDataFormat(&c_dfDIJoystick2)))
            return hr;

        // Set the cooperative level to let DInput know how this device should
        // interact with the system and with other DInput applications.
        if (FAILED(hr = g_pJoystick->SetCooperativeLevel(hWnd, DISCL_EXCLUSIVE |
            DISCL_FOREGROUND)))
            return hr;

        // Enumerate the joystick objects. The callback function enabled user
        // interface elements for objects that are found, and sets the min/max
        // values property for discovered axes.
        if (FAILED(hr = g_pJoystick->EnumObjects(EnumObjectsCallback,
            (VOID*)hWnd, DIDFT_ALL)))
            return hr;

        return S_OK;
    }

    static BOOL CALLBACK EnumJoysticksCallback(const DIDEVICEINSTANCE* pdidInstance,
        VOID* pContext)
    {
        auto pEnumContext = reinterpret_cast<DI_ENUM_CONTEXT*>(pContext);
        HRESULT hr;

        //if (g_bFilterOutXinputDevices && IsXInputDevice(&pdidInstance->guidProduct))
        //    return DIENUM_CONTINUE;

        // Skip anything other than the perferred joystick device as defined by the control panel.  
        // Instead you could store all the enumerated joysticks and let the user pick.
        if (pEnumContext->bPreferredJoyCfgValid &&
            !IsEqualGUID(pdidInstance->guidInstance, pEnumContext->pPreferredJoyCfg->guidInstance))
            return DIENUM_CONTINUE;

        // Obtain an interface to the enumerated joystick.
        hr = g_pDI->CreateDevice(pdidInstance->guidInstance, &g_pJoystick, nullptr);

        // If it failed, then we can't use this joystick. (Maybe the user unplugged
        // it while we were in the middle of enumerating it.)
        if (FAILED(hr))
            return DIENUM_CONTINUE;

        // Stop enumeration. Note: we're just taking the first joystick we get. You
        // could store all the enumerated joysticks and let the user pick.
        return DIENUM_STOP;
    }

    static BOOL CALLBACK EnumObjectsCallback(const DIDEVICEOBJECTINSTANCE* pdidoi, VOID* pContext)
    {
        HWND hDlg = (HWND)pContext;

        static int nSliderCount = 0;  // Number of returned slider controls
        static int nPOVCount = 0;     // Number of returned POV controls

                                      // For axes that are returned, set the DIPROP_RANGE property for the
                                      // enumerated axis in order to scale min/max values.
        if (pdidoi->dwType & DIDFT_AXIS)
        {
            DIPROPRANGE diprg;
            diprg.diph.dwSize = sizeof(DIPROPRANGE);
            diprg.diph.dwHeaderSize = sizeof(DIPROPHEADER);
            diprg.diph.dwHow = DIPH_BYID;
            diprg.diph.dwObj = pdidoi->dwType; // Specify the enumerated axis
            diprg.lMin = -1000;
            diprg.lMax = +1000;

            // Set the range for the axis
            if (FAILED(g_pJoystick->SetProperty(DIPROP_RANGE, &diprg.diph)))
                return DIENUM_STOP;

        }
        return DIENUM_CONTINUE;
    }

    HRESULT InternalUpdate(DIJOYSTATE2& js)
    {
        HRESULT hr;
        TCHAR strText[512] = { 0 }; // Device state text

        if (!g_pJoystick)
            return S_OK;

        // Poll the device to read the current state
        hr = g_pJoystick->Poll();
        if (FAILED(hr))
        {
            // DInput is telling us that the input stream has been
            // interrupted. We aren't tracking any state between polls, so
            // we don't have any special reset that needs to be done. We
            // just re-acquire and try again.
            hr = g_pJoystick->Acquire();
            while (hr == DIERR_INPUTLOST)
                hr = g_pJoystick->Acquire();

            // hr may be DIERR_OTHERAPPHASPRIO or other errors.  This
            // may occur when the app is minimized or in the process of 
            // switching, so just try again later 
            return S_OK;
        }

        // Get the input's device state
        if (FAILED(hr = g_pJoystick->GetDeviceState(sizeof(DIJOYSTATE2), &js)))
            return hr; // The device should have been acquired during the Poll()
    
        return S_OK;
    }

private:
    struct DI_ENUM_CONTEXT
    {
        DIJOYCONFIG* pPreferredJoyCfg;
        bool bPreferredJoyCfgValid;
    };

    static LPDIRECTINPUT8          g_pDI;
    static LPDIRECTINPUTDEVICE8    g_pJoystick;
};

LPDIRECTINPUT8          DInput::g_pDI = nullptr;
LPDIRECTINPUTDEVICE8    DInput::g_pJoystick = nullptr;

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
        //m_global.m_vector = DirectX::XMFLOAT3(-1, 1.0f, 0);
        m_global.m_vector = DirectX::XMFLOAT3(0.5f, 1.0f, -0.5f);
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

    void Set(Device& device)
    {
        DirectX::XMFLOAT3 ambientLight = DirectX::XMFLOAT3(ambient, ambient, ambient);

        #ifdef GLOBAL_POS_LIGHT
        #else
        m_global.SetName(m_global.m_isPoint ? "WorldPosLight" : (m_global.m_worldSpaceDirectional ? "WorldDirLight" : "ViewDirLight"));
        #endif

        device.SetGlobalLights(ambientLight, &m_global, 1);
    }

private:
    Light m_global;
};

void SetDeferredLights(Device& device, Camera& camera, DirectX::XMVECTOR sceneCentre, const float dt)
{
    static float time = 0;

#if 1
    const size_t numDeferredLights = /*2;*/64;
    const float ringRadius = 20.0f;
    const float ringYFreqMul = 4.0f;
    const float ringYMagMul = 10.0f;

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
        light->m_radius = 10.0f;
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

    device.SetDeferredLights(deferredLights, numDeferredLights);
    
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
        RegisterBool("Debug lights", m_debugDeferredLights);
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
    MyRegisterClass(hInstance);

    // Perform application initialization:
    HWND hWnd;
    if (!InitInstance(hInstance, nCmdShow, hWnd))
    {
        return FALSE;
    }

    HACCEL hAccelTable = LoadAccelerators(hInstance, MAKEINTRESOURCE(IDC_RENDER));
    MSG msg;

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
    DInput input(hWnd);
    {
        DefaultGlobalLights defaultGlobalLights;
        DummyTweakClass dummy;
        Scene scene;
        bool sceneHasLights = false; // TODO: improve on this

        #ifdef TWEAK_ENABLED
        //TweakSystem::Get().Dump();
        #endif

#if defined(SKINANDBONES_REF_TEST)
        SceneObject* obj = scene.Import("models\\box.ms3d"); g_cameraZoom = 20.0f;
#elif defined(TERRAIN_TEST)
        Landscape landscape(&device, "0011-emergent-landscapes-blur.jpg", "seamask-blur.tga");

        #ifdef ORBIT_CAMERA
        g_cameraRot = DirectX::XMFLOAT3(0.06f, 0, 0.67f);
        g_cameraZoom = 15.5f;
        #endif
#else
        g_cameraRot = DirectX::XMFLOAT3(0, 0, 0);
        g_cameraZoom = 0;
        ambient = 0.2f;

        const char* name = g_forceModel ? g_forceModel : g_models[0];
        int loadFlags = 0;

        if (strstr(name, "duck"))
        {
            loadFlags = Resources::LoadFlags_NoLights; g_cameraRot = DirectX::XMFLOAT3(-2.86f, 0, 0.38f); g_cameraZoom = 1.56f; ambient = 0.01f;
        }
        else if (strstr(name, "bob.md5mesh"))
        {
            loadFlags = Resources::LoadFlags_NoLights, g_cameraZoom = 50.0f;
        }
        else if (strstr(name, "ladybug"))
        {
            g_cameraRot = DirectX::XMFLOAT3(-76.7601624f, 0, 6.80737782f); g_cameraZoom = 35.0f;
            sceneHasLights = true;
        }
        else if (strstr(name, "Karen_Suit.dae"))
        {
            g_cameraZoom = 1.0f;
        }
        else if (strstr(name, "PC_ShaoJun") || strstr(name, "PC_Orelov"))
        {
            g_cameraRot = DirectX::XMFLOAT3((float)-M_PI, 0, 0);
            g_cameraZoom = 37.5f;
            //sceneHasLights = true;
            if (strstr(name, "PC_ShaoJun"))
                ambient = 0.3f;
        }
        else if (strstr(name, "Document1.dae"))
        {
            g_cameraRot = DirectX::XMFLOAT3(2.16f, 0, 0.17f);
            g_cameraZoom = 4.56f;
            sceneHasLights = true;
        }
        else if (strstr(name, "Alex.FBX"))
        {
            g_cameraRot = DirectX::XMFLOAT3((float)-M_PI, 0, 0);
            g_cameraZoom = 30.0f;
            ambient = 0.3f;
        }

        scene.Import(name, loadFlags);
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

#ifdef ORBIT_CAMERA
        if (g_cameraZoom == 0)
            g_cameraZoom = sceneRadius;
#else
        g_cameraPos.x = DirectX::XMVectorGetX(sceneCentre);
        g_cameraPos.y = DirectX::XMVectorGetY(sceneCentre);
        g_cameraPos.z = DirectX::XMVectorGetZ(sceneCentre) - (sceneRadius * 2.0f);

        #ifdef TERRAIN_TEST
        g_cameraPos = DirectX::XMFLOAT3(0, 1.0f, 0);
        CameraRotateSpeed *= 0.25f;
        CameraMoveSpeed *= 0.25f;
        #endif
#endif

        Camera camera;
        Camera::PerspectiveVars cameraPerspectiveVars;
        cameraPerspectiveVars.m_aspect = device.GetAspect();
        camera.SetPerspectiveVars(cameraPerspectiveVars);

        // create the timer after all the loading has happened
        Timer timer;

        // Main message loop:
        bool quit = false;
        while (!quit)
        {
            g_mouseMoveX = 0;
            g_mouseMoveY = 0;
            g_mouseZoom = 0;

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


            #ifdef DEBUG_ALLOW_SHADER_REBUILD
            static bool lastRebuild = false;
            bool rebuild = (g_keyStates['r'] && g_keyStates[VK_CONTROL]);
            if (rebuild && !lastRebuild)
            {
                device.RebuildAllShaders();
                #if defined(TERRAIN_TEST)
                landscape.RebuildAllShaders(&device);
                #endif
            }
            lastRebuild = rebuild;
            #endif

#ifdef ORBIT_CAMERA
            DirectX::XMMATRIX rot = DirectX::XMMatrixRotationRollPitchYaw(g_cameraRot.z, g_cameraRot.x, 0);

            DirectX::XMVECTOR pos = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0, -(sceneRadius + g_cameraZoom)));
            DirectX::XMVECTOR up = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 1, 0));

            pos = DirectX::XMVector4Transform(pos, rot);
            up = DirectX::XMVector4Transform(up, rot);

            camera.LookAt(
                DirectX::XMVectorAdd(pos, sceneCentre),
                sceneCentre,
                up);
            
#else
            // extremely circuitous way of calculating 'up'. not a great vector class
            DirectX::XMFLOAT3 up;
            {
                DirectX::FXMVECTOR fxPos = DirectX::XMLoadFloat3(&g_cameraPos);
                DirectX::FXMVECTOR fxEye = DirectX::XMLoadFloat3(&g_cameraLook);

                DirectX::FXMVECTOR fxRight = DirectX::XMLoadFloat3(&g_cameraRight);
                DirectX::FXMVECTOR fxUp = DirectX::XMVector3Cross(fxEye, fxRight);

                DirectX::XMStoreFloat3(&up, fxUp);
            }

            DirectX::XMFLOAT3 eye(g_cameraPos);
            eye.x += g_cameraLook.x;
            eye.y += g_cameraLook.y;
            eye.z += g_cameraLook.z;
            camera.LookAt(
                DirectX::XMLoadFloat3(&g_cameraPos),
                DirectX::XMLoadFloat3(&eye),
                DirectX::XMLoadFloat3(&up));
#endif
            device.SetCamera(&camera);

            float dt = timer.Update();
            dt = min(dt, 1.0f / 30.0f); // clamp maximum timestep to 30fps. largely for debugging

            #ifdef ORBIT_CAMERA
            g_cameraRot.z += (g_keyStates['w']) ? CameraRotateSpeed : 0;
            g_cameraRot.z -= (g_keyStates['s']) ? CameraRotateSpeed : 0;
            g_cameraRot.x -= (g_keyStates['a']) ? CameraRotateSpeed : 0;
            g_cameraRot.x += (g_keyStates['d']) ? CameraRotateSpeed : 0;
            g_cameraZoom += (g_keyStates['p']) ? CameraMoveSpeed : 0;
            g_cameraZoom -= (g_keyStates['l']) ? CameraMoveSpeed : 0;

            DirectX::XMFLOAT3 move;
            move.x = move.y = move.z = 0;
            move.z += (g_keyStates[VK_UP   ]) ? CameraMoveSpeed : 0;
            move.z -= (g_keyStates[VK_DOWN ]) ? CameraMoveSpeed : 0;
            move.x -= (g_keyStates[VK_LEFT ]) ? CameraMoveSpeed : 0;
            move.x += (g_keyStates[VK_RIGHT]) ? CameraMoveSpeed : 0;
            //sceneCentre = DirectX::XMVectorAdd(sceneCentre, DirectX::XMLoadFloat3(&move));

            float mouseX = (float)g_mouseMoveX * MouseSpeedMultiplier;
            float mouseZ = (float)g_mouseMoveY * MouseSpeedMultiplier;
            //Log("%.02f %.02f\n", mouseX, mouseX);
            if (g_mouseButtons & MouseL)
            {
                g_cameraRot.x += mouseX * CameraRotateSpeed;
                g_cameraRot.z += mouseZ * CameraRotateSpeed;
            }
            else if (g_mouseButtons & MouseR)
            {
                move.x -= mouseX * CameraMoveSpeed;
                move.z -= mouseZ * CameraMoveSpeed;
            }
            g_cameraZoom -= g_mouseZoom * CameraMoveSpeed * MouseSpeedMultiplier;

            DirectX::XMMATRIX viewMatrix = DirectX::XMMatrixInverse(NULL, camera.GetViewMatrix());
            viewMatrix.r[3] = DirectX::g_XMIdentityR3;
            const DirectX::XMVECTOR moveWorld = DirectX::XMVector4Transform(DirectX::XMLoadFloat3(&move), viewMatrix);
            sceneCentre = DirectX::XMVectorAdd(sceneCentre, moveWorld);

            /*
            char a[256];
            for(int i=0;i<256;i++)
                if (g_keyStates[i])
                {
                    sprintf_s(a, "%d ", i);
                    OutputDebugStringA(a);
                }

            sprintf_s(a, "%.02f, %.02f\n", move.x, move.z);
            OutputDebugStringA(a);
            */

            #else
            float lx, ly, rx, ry;
            input.Update(lx, ly, rx, ry);

            g_cameraRot.x += lx * CameraRotateSpeed * 1.5f;
            g_cameraRot.z -= ly * CameraRotateSpeed * 1.5f;

            g_cameraRot.z = min(g_cameraRot.z,  1.0f);
            g_cameraRot.z = max(g_cameraRot.z, -1.0f);

            g_cameraRot.z -= (g_keyStates[VK_UP   ]) ? CameraRotateSpeed * 0.5f : 0;
            g_cameraRot.z += (g_keyStates[VK_DOWN ]) ? CameraRotateSpeed * 0.5f : 0;
            g_cameraRot.x -= (g_keyStates[VK_LEFT ]) ? CameraRotateSpeed * 0.5f : 0;
            g_cameraRot.x += (g_keyStates[VK_RIGHT]) ? CameraRotateSpeed * 0.5f : 0;

            DirectX::XMMATRIX rot = DirectX::XMMatrixRotationRollPitchYaw(g_cameraRot.z, g_cameraRot.x, 0);
            DirectX::XMStoreFloat3(&g_cameraLook, rot.r[2]);
            DirectX::XMStoreFloat3(&g_cameraRight, rot.r[0]);

            DirectX::XMFLOAT3 move;
            move.x = move.y = move.z = 0;

            move.x += rx * CameraMoveSpeed;
            move.z -= ry * CameraMoveSpeed;

            move.z += (g_keyStates['w']) ? CameraMoveSpeed : 0;
            move.z -= (g_keyStates['s']) ? CameraMoveSpeed : 0;
            move.x -= (g_keyStates['a']) ? CameraMoveSpeed : 0;
            move.x += (g_keyStates['d']) ? CameraMoveSpeed : 0;
            move.y += (g_keyStates['p']) ? CameraMoveSpeed : 0;
            move.y -= (g_keyStates['l']) ? CameraMoveSpeed : 0;

            DirectX::XMMATRIX viewMatrix = DirectX::XMMatrixInverse(NULL, camera.GetViewMatrix());
            viewMatrix.r[3] = DirectX::g_XMIdentityR3;
            DirectX::XMVECTOR moveWorld = DirectX::XMVector4Transform(DirectX::XMLoadFloat3(&move), viewMatrix);
            
            moveWorld = DirectX::XMVectorAdd(moveWorld, DirectX::XMLoadFloat3(&g_cameraPos));
            DirectX::XMStoreFloat3(&g_cameraPos, moveWorld);
            #endif

            #ifdef SKINANDBONES_REF_TEST
            DirectX::XMMATRIX objRot = DirectX::XMMatrixRotationRollPitchYaw(0.5f, 0, 0.5f);
            obj->SetLocalMatrix(objRot);
            #endif

            #ifdef TWEAK_ENABLED
            TweakSystem::Get().Poll();
            #endif

            device.BeginFrame();

            device.SetPerFrameConstants();

            // set lights
            // note: if lights exist in the scene, they will override these
            if (!sceneHasLights)
            {
                defaultGlobalLights.Set(device);
            }

            #ifdef SKINANDBONES_REF_TEST
            #else
            if (dummy.m_debugDeferredLights)
                SetDeferredLights(device, camera, sceneCentre, dt);
            else
                device.SetDeferredLights(NULL, 0);
            #endif

            #if 0
            DirectX::XMMATRIX matrix = DirectX::XMMatrixTranslationFromVector(sceneCentre);
            Locators::Queue(matrix);
            #endif

            scene.Update(dt);
            scene.Render(&device);

            #ifdef TERRAIN_TEST
            landscape.Update(dt);

            landscape.RenderSky(&device);
            landscape.RenderTerrain(&device);
            #endif

            device.ApplyDeferredLighting();

            #ifdef TERRAIN_TEST // render water in transparent pass
            landscape.RenderWater(&device);
            #endif

            //Sphere::Queue(sceneCentre, 20.0f, true); // test sphere

            #ifdef ORBIT_CAMERA
            char a[128];
            sprintf_s(a, "cameraRot: %.02f, %.02f, %.02f cameraZoom: %.02f (sceneRadius: %.02f)", g_cameraRot.x, g_cameraRot.y, g_cameraRot.z, g_cameraZoom, sceneRadius);
            Text::Render2D(a, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-1.0f, -0.95f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));
            #else
            char a[128];
            sprintf_s(a, "g_cameraPos: %.02f, %.02f, %.02f cameraRot: %.02f, %.02f, %.02f", g_cameraPos.x, g_cameraPos.y, g_cameraPos.z, g_cameraRot.x, g_cameraRot.y, g_cameraRot.z);
            Text::Render2D(a, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-1.0f, -0.95f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));
            #endif

            device.Present();

            if (/*GetAsyncKeyState('R') || */dummy.m_needsReload || g_forceReload)
            {
                dummy.m_needsReload = false;
                g_forceReload = false;

                goto redo;
            }
        }
    }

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
    static INT g_lastMouseX, g_lastMouseY;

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
    case WM_KEYDOWN:
        // this is a terrible way to handle keyboard input, it's not even related to the sync rate
        assert(wParam < 256);
        g_keyStates[tolower((int)wParam)] = 1;
        break;
    case WM_KEYUP:
        assert(wParam < 256);
        g_keyStates[tolower((int)wParam)] = 0;
        break;
    case WM_LBUTTONDOWN:
        g_lastMouseX = GET_X_LPARAM(lParam);
        g_lastMouseY = GET_Y_LPARAM(lParam);
        break;
    case WM_MOUSEMOVE:
        {
            INT currMouseX = GET_X_LPARAM(lParam);
            INT currMouseY = GET_Y_LPARAM(lParam);
            g_mouseMoveX = currMouseX - g_lastMouseX;
            g_mouseMoveY = currMouseY - g_lastMouseY;
            g_lastMouseX = currMouseX;
            g_lastMouseY = currMouseY;
            
            g_mouseButtons = 0;
            if (wParam & MK_LBUTTON) g_mouseButtons |= MouseL;
            if (wParam & MK_RBUTTON) g_mouseButtons |= MouseR;
        }
        break;
    case WM_MOUSEWHEEL:
        {
            INT fwKeys = GET_KEYSTATE_WPARAM(wParam);
            INT zDelta = GET_WHEEL_DELTA_WPARAM(wParam);
            g_mouseZoom += zDelta;
            return 0;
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
