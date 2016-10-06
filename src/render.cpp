// render.cpp : Defines the entry point for the application.
//

#include "stdafx.h"
#include "render.h"

#include "Device.h"
#include "Scene.h"
#include "Camera.h"

#define MAX_LOADSTRING 100

// Global Variables:
HINSTANCE hInst;                                // current instance
WCHAR szTitle[MAX_LOADSTRING];                  // The title bar text
WCHAR szWindowClass[MAX_LOADSTRING];            // the main window class name

const float CameraMoveSpeed = 1.0f;
DirectX::XMFLOAT3 g_cameraPos(0, 0, -300);
DirectX::XMFLOAT3 g_cameraLook(0, 0, 1);

// Forward declarations of functions included in this code module:
ATOM                MyRegisterClass(HINSTANCE hInstance);
BOOL                InitInstance(HINSTANCE, int, HWND&);
LRESULT CALLBACK    WndProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK    About(HWND, UINT, WPARAM, LPARAM);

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

    Device device(hWnd);
    Scene scene;
    //scene.Import("duck.dae");
    //scene.Import("teapots.dae");
    //scene.Import("hierarchy.lwo");
    //scene.Import("kwxport_test_vcolors.dae");
    scene.Import("bob.md5mesh");

    Bounds sceneBounds = scene.CalcBounds();
    DirectX::XMVECTOR centre = sceneBounds.CalcCentre();
    g_cameraPos.x = DirectX::XMVectorGetX(centre);
    g_cameraPos.y = DirectX::XMVectorGetY(centre);
    g_cameraPos.z = DirectX::XMVectorGetZ(centre) - (sceneBounds.CalcRadius() * 2.0f);

    Camera camera;
    Camera::PerspectiveVars cameraPerspectiveVars;
    cameraPerspectiveVars.m_aspect = (float)device.Width / (float)device.Height;
    camera.SetPerspectiveVars(cameraPerspectiveVars);

    // Main message loop:
    while (1)
    {
        if (GetMessage(&msg, nullptr, 0, 0) == false)
            break;

        if (!TranslateAccelerator(msg.hwnd, hAccelTable, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }

#if 1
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
        camera.LookAt(g_cameraPos, eye, up);
#else
        camera.LookAt(g_cameraPos, g_cameraLook, DirectX::XMFLOAT3(0, 1, 0));
#endif

        device.SetCamera(&camera);

        scene.Update();
        scene.Render(&device);

        device.Present();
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
        switch (wParam)
        {
        case 'w': g_cameraPos.z += CameraMoveSpeed; break;
        case 's': g_cameraPos.z -= CameraMoveSpeed; break;
        case 'a': g_cameraPos.x -= CameraMoveSpeed; break;
        case 'd': g_cameraPos.x += CameraMoveSpeed; break;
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
