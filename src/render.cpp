// render.cpp : Defines the entry point for the application.
//

#include "stdafx.h"
#include "render.h"

#include "Device.h"
#include "Scene.h"
#include "Camera.h"

#include <math.h>

#define MAX_LOADSTRING 100

// Global Variables:
HINSTANCE hInst;                                // current instance
WCHAR szTitle[MAX_LOADSTRING];                  // The title bar text
WCHAR szWindowClass[MAX_LOADSTRING];            // the main window class name

const float CameraMoveSpeed = 1.0f;
const float CameraRotateSpeed = ((float)M_PI * 2.0f) / 60.0f;

#define ORBIT_CAMERA

#ifdef ORBIT_CAMERA
DirectX::XMFLOAT3 g_cameraPos(0, 0, 0);
#else
DirectX::XMFLOAT3 g_cameraPos(0, 0, -300);
DirectX::XMFLOAT3 g_cameraLook(0, 0, 1);
#endif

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

    Device device(hWnd); // additional scope block to ensure device is destructed last
    {
        Scene scene;
        //scene.Import("models\\duck.dae");
        //scene.Import("models\\teapots.dae");
        //scene.Import("models\\hierarchy.lwo");
        //scene.Import("models\\kwxport_test_vcolors.dae");
        //scene.Import("models\\bob.md5mesh"); g_cameraPos.y = 50.0f; //g_cameraPos.x = -(float)M_PI; g_cameraPos.z = (float)M_PI_2; 
        //scene.Import("models\\ladybug\\ladybug.dae"); g_cameraPos = DirectX::XMFLOAT3(-3.77f, 44.0f, -0.523f);
        scene.Import("models\\teapot_instancenodes.dae");
        //scene.Import("models\\coke\\Bottle Coca-Cola N080710.3ds");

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
#else
        g_cameraPos.x = DirectX::XMVectorGetX(sceneCentre);
        g_cameraPos.y = DirectX::XMVectorGetY(sceneCentre);
        g_cameraPos.z = DirectX::XMVectorGetZ(sceneCentre) - (sceneRadius * 2.0f);
#endif

        Camera camera;
        Camera::PerspectiveVars cameraPerspectiveVars;
        cameraPerspectiveVars.m_aspect = (float)device.Width / (float)device.Height;
        camera.SetPerspectiveVars(cameraPerspectiveVars);

        // create the timer after all the loading has happened
        Timer timer;

        // Main message loop:
        while (1)
        {
            if (PeekMessage(&msg, nullptr, 0, 0, FALSE))
                if (GetMessage(&msg, nullptr, 0, 0) == false)
                    break;

            if (!TranslateAccelerator(msg.hwnd, hAccelTable, &msg))
            {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }

#ifdef ORBIT_CAMERA
            /*DirectX::XMMATRIX xRot = DirectX::XMMatrixRotationY(g_cameraPos.x);
            DirectX::XMMATRIX yRot = DirectX::XMMatrixRotationX(g_cameraPos.z);
            DirectX::XMMATRIX rot = xRot * yRot;*/
            DirectX::XMMATRIX rot = DirectX::XMMatrixRotationRollPitchYaw(g_cameraPos.z, g_cameraPos.x, 0);

            DirectX::XMVECTOR pos = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0, -(sceneRadius + g_cameraPos.y)));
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

                DirectX::XMFLOAT3 right(1, 0, 0);
                DirectX::FXMVECTOR fxRight = DirectX::XMLoadFloat3(&right);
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
            scene.Update(dt);
            scene.Render(&device);

            device.Present();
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

    hWnd = CreateWindowW(
        szWindowClass, 
        szTitle, 
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, 
        0, 
        Device::Width, 
        Device::Height, 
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
            case IDM_EXIT:
                DestroyWindow(hWnd);
                break;
            default:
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
    case WM_CHAR:
        // this is a terrible way to handle keyboard input, it's not even related to the sync rate
        switch (tolower(wParam))
        {
#ifdef ORBIT_CAMERA
        case 'w': g_cameraPos.z += CameraRotateSpeed; break;
        case 's': g_cameraPos.z -= CameraRotateSpeed; break;
        case 'a': g_cameraPos.x -= CameraRotateSpeed; break;
        case 'd': g_cameraPos.x += CameraRotateSpeed; break;
#else
        case 'w': g_cameraPos.z += CameraMoveSpeed; break;
        case 's': g_cameraPos.z -= CameraMoveSpeed; break;
        case 'a': g_cameraPos.x -= CameraMoveSpeed; break;
        case 'd': g_cameraPos.x += CameraMoveSpeed; break;
#endif
        case 'p': g_cameraPos.y += CameraMoveSpeed; break;
        case 'l': g_cameraPos.y -= CameraMoveSpeed; break;
        }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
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
