#include "stdafx.h"
#include "System/Windows/WindowsInput.h"
#include "System/Windows/WindowsApplicationInitData.h"
#include "System/Windows/DX8InputJoystick.h"
#include "System/Windows/DX8InputKeyboard.h"
#include "System/Windows/DX8InputMouse.h"
#include "System/Log.h"
#include <windowsx.h> // GET_X_LPARAM() etc

//

//#define DEBUG_LOG_JOYSTICK
//#define DEBUG_LOG_KEYBOARD_MOUSE
//#define DEBUG_LOG_ACQUIRE_SPAM // we clearly have a manual unacquire issue, but this also spams when we lose focus

// experiemnt: use RAWINPUT mouse to see if it's any more precsie
// - code: https://gamedev.stackexchange.com/questions/72114/how-do-i-handle-directx-mouse-events
// - this suggests they're the same: https://docs.microsoft.com/en-us/windows/win32/dxtecharts/taking-advantage-of-high-dpi-mouse-movement
//#define RAWINPUT_MOUSE
//#define RAWINPUT_MOUSE_LOG_ON_CHANGE
//#define RAWINPUT_MOUSE_LOG_PER_FRAME

//
// DirectInput joystick code
// thanks: https://code.msdn.microsoft.com/windowsdesktop/DirectInput-Samples-8ac6f5e3
//

#define DIRECTINPUT_VERSION 0x0800

#include <dinput.h>
#include <dinputd.h>

#pragma comment(lib, "dinput8.lib")
#pragma comment(lib, "dxguid.lib")

//-----------------------------------------------------------------------------
LPDIRECTINPUT8          g_pDI = nullptr;
Joystick*               g_pJoystick = nullptr;
Keyboard*               g_pKeyboard = nullptr;
Mouse*                  g_pMouse = nullptr;

//-----------------------------------------------------------------------------
// Name: InitDirectInput()
// Desc: Initialize the DirectInput variables.
//-----------------------------------------------------------------------------
HRESULT InitDirectInput(HWND hDlg)
{
    HRESULT hr;

    // Register with the DirectInput subsystem and get a pointer
    // to a IDirectInput interface we can use.
    // Create a DInput object
    if (FAILED(hr = DirectInput8Create(GetModuleHandle(nullptr), DIRECTINPUT_VERSION,
        IID_IDirectInput8, (VOID**)&g_pDI, nullptr)))
        return hr;

    g_pJoystick = Joystick::Create(hDlg, g_pDI);
    g_pKeyboard = Keyboard::Create(hDlg, g_pDI);
#ifdef RAWINPUT_MOUSE
#else
    g_pMouse = Mouse::Create(hDlg, g_pDI);
#endif

    return hr;
}

VOID FreeDirectInput()
{
    delete g_pJoystick;
    g_pJoystick = NULL;

    delete g_pKeyboard;
    g_pKeyboard = NULL;

#ifdef RAWINPUT_MOUSE
#else
    delete g_pMouse;
    g_pMouse = NULL;
#endif

    SAFE_RELEASE(g_pDI);
}

void DeadZone(LONG& l)
{
    if (abs(l) < 100)
        l = 0;

    // first frame crap?
    if (abs(l) > 1000.0f)
        l = 0;
}

//
// Keyboard code resurrectish from subclass.h in Commit a9cb1f10
//
// note: the call order of this is controlled by when you process window messages,
// ie. DispatchMessage(). currently i do this at the start of the update loop.
//

HWND            g_hWnd;
WNDPROC         g_hOldWndProc;
byte            g_oldKeyStates[256] = { 0 };
byte            g_keyStates[256] = { 0 };
float           g_autoRepeat[256] = { 0 };
Input::State    g_state;

float           g_keyboardDelay = 0.5f;
float           g_keyboardRepeat = 0.1f;

#ifdef RAWINPUT_MOUSE
int             g_mouseButtons = 0;
#endif

LRESULT StaticWndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_ACTIVATE:
        // clunky bit of joystick code
        if (WA_INACTIVE != wParam && g_pJoystick)
        {
            g_pJoystick->WM_Activate();
        }
        break;
#ifdef RAWINPUT_MOUSE
    case WM_INPUT:
        {
            HRAWINPUT hRawInput = (HRAWINPUT)lParam;

            UINT iBuffer;
            GetRawInputData(hRawInput, RID_INPUT, nullptr, &iBuffer, sizeof(RAWINPUTHEADER));

            BYTE* buffer = new BYTE[iBuffer];
            assert(buffer);

            UINT readSize = GetRawInputData(hRawInput, RID_INPUT, buffer, &iBuffer, sizeof(RAWINPUTHEADER));
            assert(readSize == iBuffer);

            RAWINPUT* pRI = (RAWINPUT*)buffer;

            switch (pRI->header.dwType)
            {
            case RIM_TYPEMOUSE:
                {
                    const RAWMOUSE& data = pRI->data.mouse;

                    #ifdef RAWINPUT_MOUSE_LOG_ON_CHANGE
                    Log("%d %d %d\n", data.lLastX, data.lLastY, data.ulButtons);
                    #endif

                    if (data.usFlags & MOUSE_MOVE_ABSOLUTE)
                        Log("absolute mouse position!\n");
                    else
                    {
                        g_state.m_mouseMoveX = data.lLastX;
                        g_state.m_mouseMoveY = data.lLastY;
                    }

                    if (data.ulButtons & RI_MOUSE_LEFT_BUTTON_DOWN)
                    {
                        Log("mouse down\n");
                        g_mouseButtons |= Input::State::MouseButtonL;
                    }
                    else if (data.ulButtons & RI_MOUSE_LEFT_BUTTON_UP)
                    {
                        Log("mouse up\n");
                        g_mouseButtons &= ~Input::State::MouseButtonL;
                    }

                    if (data.ulButtons & RI_MOUSE_RIGHT_BUTTON_DOWN)
                        g_mouseButtons |=  Input::State::MouseButtonR;
                    else if (data.ulButtons & RI_MOUSE_RIGHT_BUTTON_UP)
                        g_mouseButtons &= ~Input::State::MouseButtonR;
                }
                break;
            }
        }
        break;
#endif
    }

    return CallWindowProc(g_hOldWndProc, hWnd, message, wParam, lParam);
}

//
// public interface
//

void Input::WM_Create(HWND hMainWnd)
{
#ifdef RAWINPUT_MOUSE
    RAWINPUTDEVICE rID;

    rID.usUsagePage = 1;
    rID.usUsage = 2;
    rID.dwFlags = 0;
    rID.hwndTarget = hMainWnd;
    if (!RegisterRawInputDevices(&rID, 1, sizeof(RAWINPUTDEVICE)))
    {
        // handle failure
        assert(false);
    }
#endif
}

void Input::Init(const ApplicationInitData& initData)
{
    const WindowsApplicationInitData& winInitData = (const WindowsApplicationInitData&)initData;
    HWND hMainWnd = winInitData.m_hWnd;

    HRESULT hRes = InitDirectInput(hMainWnd);

    g_hWnd = hMainWnd;
    g_hOldWndProc = (WNDPROC)SetWindowLongPtr(hMainWnd, GWLP_WNDPROC, (LONG_PTR)StaticWndProc);

    /*FILTERKEYS filterKeys;
    filterKeys.cbSize = sizeof(filterKeys);
    if (SystemParametersInfo(SPI_GETFILTERKEYS, 0, &filterKeys, 0))
    {
        g_keyboardDelay = (float)filterKeys.iDelayMSec / 1000.0f;
        g_keyboardRepeat = (float)filterKeys.iRepeatMSec / 1000.0f;
    }*/
}

void Input::Done()
{
    SetWindowLongPtr(g_hWnd, GWLP_WNDPROC, (LONG_PTR)g_hOldWndProc);

    FreeDirectInput();
}

void Input::PreMessageLoopUpdate()
{
    memset(&g_state, 0, sizeof(g_state));

    memcpy(g_oldKeyStates, g_keyStates, sizeof(g_keyStates));
}

// nb. mouse and keyboard inputs will have been updated during wndproc
void Input::Update(float dt)
{
    HRESULT hr = S_OK;

#ifdef DEBUG_LOG_ACQUIRE_SPAM
    bool doAcquireLogging = true;
#else
    bool doAcquireLogging = false;
#endif

    // joystick
    if (g_pJoystick)
    {
        DIJOYSTATE2 joyState;

        hr = g_pJoystick->Update(joyState);

        if (hr == S_OK)
        {
            DeadZone(joyState.lX);
            DeadZone(joyState.lY);
            DeadZone(joyState.lRx);
            DeadZone(joyState.lRy);
            DeadZone(joyState.lZ);

            g_state.m_padLX = float(joyState.lX) / 1000.0f;
            g_state.m_padLY = float(joyState.lY) / 1000.0f;
            g_state.m_padRX = float(joyState.lRx) / 1000.0f;
            g_state.m_padRY = float(joyState.lRy) / 1000.0f;

            g_state.m_padShoulder = float(joyState.lZ) / 1000.0f;
        }

        #ifdef DEBUG_LOG_JOYSTICK
        Log("lX:%d,lY:%d lRx:%d,lRy:%d\n", joyState.lX, joyState.lY, joyState.lRx, joyState.lRy);
        Log("%.04f, %.04f %.04f,%.04f %.04f\n", g_state.m_padLX, g_state.m_padLY, g_state.m_padRX, g_state.m_padRY, g_state.m_padShoulder);
        #endif
    }

    // keyboard
    if (g_pKeyboard)
    {
        g_pKeyboard->Update(g_keyStates, doAcquireLogging);

        // auto-repeat logic
        for (int i = 0; i < 256; ++i)
        {
            float& repeat = g_autoRepeat[i];

            if (Held(i))
            {
                bool retrigger = false;

                if (Pressed(i))
                    repeat = g_keyboardDelay;

                if (repeat != 0)
                {
                    repeat -= dt;
                    if (repeat < 0)
                    {
                        retrigger = true;
                        repeat += g_keyboardRepeat;
                    }
                }

                if (retrigger)
                    g_oldKeyStates[i] = false;
            }
            else
            {
                repeat = 0;
            }
        }
    }

    #ifdef DEBUG_LOG_KEYBOARD_MOUSE
    OutputDebugStringA("Keys: ");

    char a[256];
    for (int i = 0; i < 256; i++)
    {
        if (g_keyStates[i])
        {
            sprintf_s(a, "%d ", i);
            OutputDebugStringA(a);
        }
    }

    OutputDebugStringA("\n");
    #endif

    // mouse
#ifdef RAWINPUT_MOUSE
    g_state.m_mouseButtons = g_mouseButtons;
    #ifdef RAWINPUT_MOUSE_LOG_PER_FRAME
    Log("%d %d\n", g_state.m_mouseMoveX, g_state.m_mouseMoveY);
    #endif
#else
    if (g_pMouse)
    {
        DIMOUSESTATE mouseState = { 0 };
        g_pMouse->Update(mouseState, doAcquireLogging);
        g_state.m_mouseMoveX = mouseState.lX;
        g_state.m_mouseMoveY = mouseState.lY;
        g_state.m_mouseWheel = mouseState.lZ;
        g_state.m_mouseButtons = 0;
        if (mouseState.rgbButtons[0])
            g_state.m_mouseButtons |= Input::State::MouseButtonL;
        if (mouseState.rgbButtons[1])
            g_state.m_mouseButtons |= Input::State::MouseButtonR;

        POINT absPos;
        if (GetCursorPos(&absPos) && ScreenToClient(g_hWnd, &absPos))
        {
            RECT wndRect;
            GetWindowRect(g_hWnd, &wndRect);
            LONG w = (wndRect.right + 1) - wndRect.left;
            LONG h = (wndRect.bottom + 1) - wndRect.top;
            g_state.m_mouseHomX = (((float)absPos.x / (float)w) * 2.0f) - 1.0f;
            g_state.m_mouseHomY = (((float)absPos.y / (float)h) * 2.0f) - 1.0f;

            g_state.m_mouseHomY = -g_state.m_mouseHomY;

            g_state.m_mouseHomX = std::max(-1.0f, std::min(g_state.m_mouseHomX, 1.0f));
            g_state.m_mouseHomY = std::max(-1.0f, std::min(g_state.m_mouseHomY, 1.0f));
        }

        #if 0
        Log("%4.02f %4.02f\n", g_state.m_mouseHomX, g_state.m_mouseHomY);
        #endif

        #ifdef RAWINPUT_MOUSE_LOG_PER_FRAME
        Log("%d %d\n", g_state.m_mouseMoveX, g_state.m_mouseMoveY);
        #endif
    }
#endif
}

void Input::EndFrame()
{
    // we don't need this, but it simplified android code
}

const Input::State& Input::GetState()
{
    return g_state;
}

bool Input::Held(int key)
{
    assert(key < ARRAY_SIZE(g_keyStates));
    return (g_keyStates[key] != 0);
}

bool Input::Pressed(int key)
{
    assert(key < ARRAY_SIZE(g_keyStates));

    bool last = (g_oldKeyStates[key] != 0);
    bool curr = (g_keyStates[key] != 0);

    return curr && !last;
}

bool Input::Released(int key)
{
    assert(key < ARRAY_SIZE(g_keyStates));

    bool last = (g_oldKeyStates[key] != 0);
    bool curr = (g_keyStates[key] != 0);

    return last && !curr;
}
