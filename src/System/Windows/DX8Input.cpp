#include "stdafx.h"
#include "System/Input.h"
#include "System/Windows/DX8InputJoystick.h"
#include "System/Windows/DX8InputKeyboard.h"
#include "System/Windows/DX8InputMouse.h"
#include "System/Log.h"
#include <windowsx.h> // GET_X_LPARAM() etc

//

//#define DEBUG_LOG_JOYSTICK
//#define DEBUG_LOG_KEYBOARD_MOUSE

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
    g_pMouse = Mouse::Create(hDlg, g_pDI);

    return hr;
}

VOID FreeDirectInput()
{
    delete g_pJoystick;
    g_pJoystick = NULL;

    delete g_pKeyboard;
    g_pKeyboard = NULL;

    delete g_pMouse;
    g_pMouse = NULL;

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

    }

    return CallWindowProc(g_hOldWndProc, hWnd, message, wParam, lParam);
}

//
// public interface
//

void Input::Init(HWND hMainWnd)
{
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
        g_pKeyboard->Update(g_keyStates);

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
    if (g_pMouse)
    {
        DIMOUSESTATE mouseState = { 0 };
        g_pMouse->Update(mouseState);
        g_state.m_mouseMoveX = mouseState.lX;
        g_state.m_mouseMoveY = mouseState.lY;
        g_state.m_mouseWheel = mouseState.lZ;
        g_state.m_mouseButtons = 0;
        if (mouseState.rgbButtons[0])
            g_state.m_mouseButtons |= Input::State::MouseButtonL;
        if (mouseState.rgbButtons[1])
            g_state.m_mouseButtons |= Input::State::MouseButtonR;
    }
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
