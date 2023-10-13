#include "stdafx.h"
#include "System/Application.h"
#include "System/Log.h"
#include "System/Windows/WindowsApplicationInitData.h"
#include "System/Windows/WindowsInput.h"
#include "resource/resource.h"
#include <iostream>
#include <sstream>

// probably these are a bit dubious
#include "Tweak/TweakWindow/TweakWindow.h"
#include "Renderer/DebugUtil/Options/TweakOptions.h"

#if 0 // fake my phone aspect ratio, for debugging
const int DisplayW = 540;//1024;
const int DisplayH = 1115;//768;
#elif 1
const int DisplayW = 1600;//1024;
const int DisplayH = 900;//768;
#else // test at 4k
const int DisplayW = 1920 * 2;
const int DisplayH = 1080 * 2;
#endif

const int MAX_LOADSTRING = 100;

HINSTANCE hInst;                                // current instance
WCHAR szTitle[MAX_LOADSTRING];                  // The title bar text
WCHAR szWindowClass[MAX_LOADSTRING];            // the main window class name

const int IDM_FirstModel = 5000; // seems out of the way of anything we create in resource editor
const int IDM_FirstOption = 6000;
HMENU g_modelMenu;
HMENU g_optionsMenu;

std::vector<std::string> g_samples;
int g_sampleToRun = -1;
std::vector<bool> g_options;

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

void SetSelectedSample(const int sample)
{
    MENUITEMINFO itemInfo = { sizeof(MENUITEMINFO) };

    itemInfo.fMask = MIIM_STATE;
    for (int i = 0; i < g_samples.size(); ++i)
    {
        if (i == sample)
            itemInfo.fState |= MF_CHECKED;
        else
            itemInfo.fState &= ~MF_CHECKED;

        BOOL ok = SetMenuItemInfo(g_modelMenu, IDM_FirstModel + i, FALSE, &itemInfo);
        assert(ok);
    }
}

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
            {
                if (wmId >= IDM_FirstModel && wmId < IDM_FirstModel + g_samples.size())
                {
                    g_sampleToRun = wmId - IDM_FirstModel;
                    SetSelectedSample(g_sampleToRun);
                }
                else if (wmId >= IDM_FirstOption && wmId < IDM_FirstOption + g_options.size())
                {
                    MENUITEMINFO itemInfo = { sizeof(MENUITEMINFO) };
                    itemInfo.fMask = MIIM_STATE;

                    if (GetMenuItemInfo(g_optionsMenu, wmId, FALSE, &itemInfo))
                    {
                        itemInfo.fState ^= MF_CHECKED;
                        SetMenuItemInfo(g_optionsMenu, wmId, FALSE, &itemInfo);

                        g_options[wmId - IDM_FirstOption] = (itemInfo.fState & MF_CHECKED);
                    }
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

ATOM MyRegisterClass(HINSTANCE hInstance)
{
    WNDCLASSEXW wcex;

    wcex.cbSize = sizeof(WNDCLASSEX);

    wcex.style = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc = WndProc;
    wcex.cbClsExtra = 0;
    wcex.cbWndExtra = 0;
    wcex.hInstance = hInstance;
    wcex.hIcon = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_RENDER));
    wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wcex.lpszMenuName = MAKEINTRESOURCEW(IDC_RENDER);
    wcex.lpszClassName = szWindowClass;
    wcex.hIconSm = LoadIcon(wcex.hInstance, MAKEINTRESOURCE(IDI_SMALL));

    return RegisterClassExW(&wcex);
}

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

// https://stackoverflow.com/questions/16703835/how-can-i-see-cout-output-in-a-non-console-application
#if 0 // literally open a console window: cute, but a bit messy
void RedirectConsole()
{
    
    AllocConsole();
    freopen("CONOUT$", "w", stdout);
    freopen("CONOUT$", "w", stderr);
}
#elif 0 // redirects to a buffer, but you have to manually flush it with sync()
class dbg_stream_for_cout
    : public std::stringbuf
{
public:
    ~dbg_stream_for_cout() { sync(); }
    int sync()
    {
        ::OutputDebugStringA(str().c_str());
        str(std::string()); // Clear the string buffer
        return 0;
    }
};
dbg_stream_for_cout g_DebugStreamFor_cout;

void RedirectConsole()
{
    std::cout.rdbuf(&g_DebugStreamFor_cout); // Redirect std::cout to OutputDebugString!
    std::cout.rdbuf()->pubsetbuf(nullptr, 0);
}
#else
void RedirectConsole()
{
    // noop
}
#endif

int APIENTRY wWinMain(
    _In_ HINSTANCE      hInstance,
    _In_opt_ HINSTANCE  hPrevInstance,
    _In_ LPWSTR         lpCmdLine,
    _In_ int            nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);

    RedirectConsole();

    if (!wcscmp(lpCmdLine, L"-wait"))
    {
        // while( !::IsDebuggerPresent() ) ::Sleep(100); // to avoid 100% CPU load
        MessageBox(0, L"Press OK to continue", L"-wait parameter supplied", MB_OK);
    }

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
    assert(hAccelTable);

    WindowsApplicationInitData initData;
    initData.m_displayW = DisplayW;
    initData.m_displayH = DisplayH;
    initData.m_hWnd = hWnd;
    initData.m_hInstance = hInstance;
    initData.m_nCmdShow = nCmdShow;

    HMENU hMainMenu = GetMenu(hWnd);
    int i;

    //
    gApplication->LoadConfig();

    // samples
    g_sampleToRun = 0;
    gApplication->GatherSamples(g_samples, g_sampleToRun);

    g_modelMenu = GetSubMenu(hMainMenu, 1); // nb. it needs to have any dummy child item to be a submenu
    i = 0;
    for (const std::string& model : g_samples)
    {
        BOOL ok = AppendMenuA(g_modelMenu, MF_ENABLED, IDM_FirstModel + i, model.c_str());
        i++;
    }
    DeleteMenu(g_modelMenu, 0, MF_BYPOSITION); // delete the dummy
    SetSelectedSample(g_sampleToRun);

    // options
    const std::vector<ApplicationOption>& options = gApplication->GetOptions();
    g_optionsMenu = GetSubMenu(hMainMenu, 2);
    if (g_optionsMenu)
    {
        i = 0;
        for (const ApplicationOption& option : options)
        {
            BOOL ok = AppendMenuA(g_optionsMenu, MF_ENABLED, IDM_FirstOption + i, option.m_text);
            
            MENUITEMINFOW info;
            info.cbSize = sizeof(info);
            info.fMask = MIIM_STATE;
            if (GetMenuItemInfo(g_optionsMenu, IDM_FirstOption + i, FALSE, &info))
            {
                if (option.m_state)
                    info.fState |= MF_CHECKED;

                SetMenuItemInfo(g_optionsMenu, IDM_FirstOption + i, FALSE, &info);
            }
            i++;

            g_options.push_back(option.m_state);
        }
    }

    // outer loop
    int ret = 0;
    bool quit = false;
    while (!quit)
    {
        // set args
        std::vector<std::string> args;
        args.push_back("--sample");
        args.push_back(std::to_string(g_sampleToRun));

        for (size_t o = 0; o < options.size(); ++o)
        {
            const ApplicationOption& option = options[o];
            if (g_options[o])
            {
                char argText[256];
                sprintf(argText, "--%s", option.m_arg);

                args.push_back(argText);
            }
        }
        gApplication->SetArguments(args);

        g_sampleToRun = -1;

        // run application
        if (gApplication->Init(initData, sizeof(initData)))
        {
            while (!quit)
            {
                gApplication->PreTick();

                MSG msg;
                while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
                {
                    if (!TranslateAccelerator(msg.hwnd, hAccelTable, &msg))
                    {
                        if (msg.message == WM_QUIT)
                        {
                            quit = true;
                            ret = (int)msg.wParam;
                            break;
                        }

                        TranslateMessage(&msg);
                        DispatchMessage(&msg);
                    }
                }

                if (!quit)
                {
                    if (g_sampleToRun != -1)
                        break;

                    ApplicationTickData tickData;

                    if (gApplication->Tick(tickData) == false)
                        break;
                }
            }

            gApplication->Done();
        }
    }

    return ret;
}
