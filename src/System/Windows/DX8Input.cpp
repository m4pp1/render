#include "stdafx.h"
#include "System/Input.h"
#include "DebugUtil/Log.h"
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

#define SAFE_DELETE(p)  { if(p) { delete (p);     (p)=nullptr; } }
#define SAFE_RELEASE(p) { if(p) { (p)->Release(); (p)=nullptr; } }
bool                    g_bFilterOutXinputDevices = false;

//-----------------------------------------------------------------------------
class Joystick
{
public:
    static Joystick* Create(HWND hDlg, LPDIRECTINPUT8 pDirectInput)
    {
        HRESULT hres = Init(hDlg, pDirectInput);
        if (FAILED(hres))
            return NULL;

        return new Joystick();
    }

    ~Joystick()
    {
        // Unacquire the device one last time just in case 
        // the app tried to exit while the device is still acquired.
        if (s_pJoystick)
            s_pJoystick->Unacquire();

        // Release any DirectInput objects.
        SAFE_RELEASE(s_pJoystick);
    }

    HRESULT Update(DIJOYSTATE2& js)
    {
        HRESULT hr;
        TCHAR strText[512] = { 0 }; // Device state text

        if (!s_pJoystick)
            return S_OK;

        // Poll the device to read the current state
        hr = s_pJoystick->Poll();
        if (FAILED(hr))
        {
            // DInput is telling us that the input stream has been
            // interrupted. We aren't tracking any state between polls, so
            // we don't have any special reset that needs to be done. We
            // just re-acquire and try again.
            hr = s_pJoystick->Acquire();
            while (hr == DIERR_INPUTLOST)
                hr = s_pJoystick->Acquire();

            // hr may be DIERR_OTHERAPPHASPRIO or other errors.  This
            // may occur when the app is minimized or in the process of 
            // switching, so just try again later 
            return S_OK;
        }

        // Get the input's device state
        if (FAILED(hr = s_pJoystick->GetDeviceState(sizeof(DIJOYSTATE2), &js)))
            return hr; // The device should have been acquired during the Poll()

        return S_OK;
    }

    void WM_Activate()
    {
        // clunky bit of joystick code
        if (s_pJoystick)
        {
            // Make sure the device is acquired, if we are gaining focus.
            s_pJoystick->Acquire();
        }
    }

private:
    Joystick()
    {
    }

    static HRESULT Init(HWND hDlg, LPDIRECTINPUT8 pDirectInput)
    {
        HRESULT hr;

        s_pDirectInput = pDirectInput;

        //if (g_bFilterOutXinputDevices)
        //    SetupForIsXInputDevice();

        DIJOYCONFIG PreferredJoyCfg = { 0 };
        DI_ENUM_CONTEXT enumContext;
        enumContext.pPreferredJoyCfg = &PreferredJoyCfg;
        enumContext.bPreferredJoyCfgValid = false;

        IDirectInputJoyConfig8* pJoyConfig = nullptr;
        if (FAILED(hr = pDirectInput->QueryInterface(IID_IDirectInputJoyConfig8, (void**)&pJoyConfig)))
            return hr;

        PreferredJoyCfg.dwSize = sizeof(PreferredJoyCfg);
        if (SUCCEEDED(pJoyConfig->GetConfig(0, &PreferredJoyCfg, DIJC_GUIDINSTANCE))) // This function is expected to fail if no joystick is attached
            enumContext.bPreferredJoyCfgValid = true;
        SAFE_RELEASE(pJoyConfig);

        // Look for a simple joystick we can use for this sample program.
        if (FAILED(hr = pDirectInput->EnumDevices(DI8DEVCLASS_GAMECTRL,
            EnumJoysticksCallback,
            &enumContext, DIEDFL_ATTACHEDONLY)))
            return hr;

        //if (g_bFilterOutXinputDevices)
        //    CleanupForIsXInputDevice();

        // Make sure we got a joystick
        if (!s_pJoystick)
        {
            /*MessageBox(nullptr, TEXT("Joystick not found. The sample will now exit."),
            TEXT("DirectInput Sample"),
            MB_ICONERROR | MB_OK);
            EndDialog(hDlg, 0);*/
            return S_OK;
        }

        // Set the data format to "simple joystick" - a predefined data format 
        //
        // A data format specifies which controls on a device we are interested in,
        // and how they should be reported. This tells DInput that we will be
        // passing a DIJOYSTATE2 structure to IDirectInputDevice::GetDeviceState().
        if (FAILED(hr = s_pJoystick->SetDataFormat(&c_dfDIJoystick2)))
            return hr;

        // Set the cooperative level to let DInput know how this device should
        // interact with the system and with other DInput applications.
        if (FAILED(hr = s_pJoystick->SetCooperativeLevel(hDlg, DISCL_EXCLUSIVE |
            DISCL_FOREGROUND)))
            return hr;

        // Enumerate the joystick objects. The callback function enabled user
        // interface elements for objects that are found, and sets the min/max
        // values property for discovered axes.
        if (FAILED(hr = s_pJoystick->EnumObjects(EnumObjectsCallback,
            (VOID*)hDlg, DIDFT_ALL)))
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
        hr = s_pDirectInput->CreateDevice(pdidInstance->guidInstance, &s_pJoystick, nullptr);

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
            if (FAILED(s_pJoystick->SetProperty(DIPROP_RANGE, &diprg.diph)))
                return DIENUM_STOP;

        }
        return DIENUM_CONTINUE;
    }

    struct DI_ENUM_CONTEXT
    {
        DIJOYCONFIG* pPreferredJoyCfg;
        bool bPreferredJoyCfgValid;
    };


    static LPDIRECTINPUTDEVICE8 s_pJoystick;
    static LPDIRECTINPUT8 s_pDirectInput;
};

LPDIRECTINPUTDEVICE8 Joystick::s_pJoystick = nullptr;
LPDIRECTINPUT8 Joystick::s_pDirectInput = nullptr;

//-----------------------------------------------------------------------------
// props: http://www.rastertek.com/dx11tut13.html
class Keyboard
{
public:
    static Keyboard* Create(HWND hDlg, LPDIRECTINPUT8 pDirectInput)
    {
        HRESULT hres = Init(hDlg, pDirectInput);
        if (FAILED(hres))
            return NULL;

        return new Keyboard();
    }

    ~Keyboard()
    {
        if (s_pKeyboard)
        {
            s_pKeyboard->Unacquire();
            SAFE_RELEASE(s_pKeyboard);
        }
    }

    static const int NumKeys = 256;
    typedef byte KeyboardState[NumKeys];

    bool Update(KeyboardState& keyboardState)
    {
        KeyboardState dikState;

        memset(keyboardState, 0, sizeof(keyboardState));

        if (InternalUpdate(dikState))
        {
            for (int i = 0; i < NumKeys; ++i)
            {
                if (dikState[i] != 0)
                {
                    int vk = DikToVK(i);
                    if (vk != -1)
                        keyboardState[vk] = dikState[i];
                }
            }

            // map to generic shift
            if (dikState[DIK_LSHIFT])
                keyboardState[VK_SHIFT] = dikState[DIK_LSHIFT];
            else if (dikState[DIK_RSHIFT])
                keyboardState[VK_SHIFT] = dikState[DIK_LSHIFT];

            return true;
        }

        return false;
    }

private:
    static HRESULT Init(HWND hDlg, LPDIRECTINPUT8 pDirectInput)
    {
        HRESULT hres = pDirectInput->CreateDevice(GUID_SysKeyboard, &s_pKeyboard, NULL);
        if (FAILED(hres))
            return hres;

        hres = s_pKeyboard->SetDataFormat(&c_dfDIKeyboard);
        if (FAILED(hres))
            return hres;

        hres = s_pKeyboard->SetCooperativeLevel(hDlg, DISCL_FOREGROUND | DISCL_EXCLUSIVE);
        if (FAILED(hres))
            return hres;

        hres = s_pKeyboard->Acquire();
        if (FAILED(hres))
            return hres;

        return hres;
    }

    bool InternalUpdate(KeyboardState& keyboardState)
    {
        HRESULT hres = s_pKeyboard->GetDeviceState(sizeof(keyboardState), (LPVOID)&keyboardState);
        if (FAILED(hres))
        {
            if ((hres == DIERR_INPUTLOST) || (hres == DIERR_NOTACQUIRED))
                s_pKeyboard->Acquire();

            return false;
        }

        return true;
    }

    // tbh callers shouldn't be using VK_ either, we should add enums to System/Input.
    // see http://www.kbdedit.com/manual/low_level_vk_list.html
    int DikToVK(int dik)
    {
        #define HANDLE_ASCII(dik) case DIK_##dik: return #dik[0];
        switch (dik)
        {
        HANDLE_ASCII(Q)
        HANDLE_ASCII(W)
        HANDLE_ASCII(E)
        HANDLE_ASCII(R)
        HANDLE_ASCII(T)
        HANDLE_ASCII(Y)
        HANDLE_ASCII(U)
        HANDLE_ASCII(I)
        HANDLE_ASCII(O)
        HANDLE_ASCII(P)

        HANDLE_ASCII(A)
        HANDLE_ASCII(S)
        HANDLE_ASCII(D)
        HANDLE_ASCII(F)
        HANDLE_ASCII(G)
        HANDLE_ASCII(H)
        HANDLE_ASCII(J)
        HANDLE_ASCII(K)
        HANDLE_ASCII(L)

        HANDLE_ASCII(Z)
        HANDLE_ASCII(X)
        HANDLE_ASCII(C)
        HANDLE_ASCII(V)
        HANDLE_ASCII(B)
        HANDLE_ASCII(N)
        HANDLE_ASCII(M)

        HANDLE_ASCII(0)
        HANDLE_ASCII(1)
        HANDLE_ASCII(2)
        HANDLE_ASCII(3)
        HANDLE_ASCII(4)
        HANDLE_ASCII(5)
        HANDLE_ASCII(6)
        HANDLE_ASCII(7)
        HANDLE_ASCII(8)
        HANDLE_ASCII(9)

        case DIK_SPACE:     return VK_SPACE;

        case DIK_TAB:       return VK_TAB;

        case DIK_UP:        return VK_UP;
        case DIK_DOWN:      return VK_DOWN;
        case DIK_LEFT:      return VK_LEFT;
        case DIK_RIGHT:     return VK_RIGHT;

        case DIK_NUMPAD0:   return VK_NUMPAD0;
        case DIK_NUMPAD1:   return VK_NUMPAD1;
        case DIK_NUMPAD2:   return VK_NUMPAD2;
        case DIK_NUMPAD3:   return VK_NUMPAD4;
        case DIK_NUMPAD4:   return VK_NUMPAD5;
        case DIK_NUMPAD6:   return VK_NUMPAD6;
        case DIK_NUMPAD7:   return VK_NUMPAD7;
        case DIK_NUMPAD8:   return VK_NUMPAD8;
        case DIK_NUMPAD9:   return VK_NUMPAD9;

        case DIK_LSHIFT:    return VK_LSHIFT;
        case DIK_RSHIFT:    return VK_RSHIFT;
        case DIK_LALT:      return VK_LMENU;
        case DIK_RALT:      return VK_RMENU;
        case DIK_LCONTROL:  return VK_LCONTROL;
        case DIK_RCONTROL:  return VK_RCONTROL;

        default:
        return -1;
        }
        #undef HANDLE_ASCCII
    }

    static IDirectInputDevice8* s_pKeyboard;
};

IDirectInputDevice8* Keyboard::s_pKeyboard;

//-----------------------------------------------------------------------------
// props: http://www.rastertek.com/dx11tut13.html
class Mouse
{
public:
    static Mouse* Create(HWND hDlg, LPDIRECTINPUT8 pDirectInput)
    {
        HRESULT hres = Init(hDlg, pDirectInput);
        if (FAILED(hres))
            return NULL;

        return new Mouse();
    }

    ~Mouse()
    {
        if (s_pMouse)
        {
            s_pMouse->Unacquire();
            SAFE_RELEASE(s_pMouse);
        }
    }

    bool Update(DIMOUSESTATE& mouseState)
    {
        HRESULT hres = s_pMouse->GetDeviceState(sizeof(mouseState), (LPVOID)&mouseState);
        if (FAILED(hres))
        {
            if ((hres == DIERR_INPUTLOST) || (hres == DIERR_NOTACQUIRED))
                s_pMouse->Acquire();
            
            return false;
        }

        // TODO: maintain mouse x/y by adding m_mouseState.IX/IY deltas and clamp to screen/window size

        return true;
    }

private:
    static HRESULT Init(HWND hDlg, LPDIRECTINPUT8 pDirectInput)
    {
        HRESULT hres = pDirectInput->CreateDevice(GUID_SysMouse, &s_pMouse, NULL);
        if (FAILED(hres))
            return hres;

        hres = s_pMouse->SetDataFormat(&c_dfDIMouse);
        if (FAILED(hres))
            return hres;

        hres = s_pMouse->SetCooperativeLevel(hDlg, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
        if (FAILED(hres))
            return hres;

        hres = s_pMouse->Acquire();
        if (FAILED(hres))
            return hres;

        return hres;
    }

    static IDirectInputDevice8* s_pMouse;
};

IDirectInputDevice8* Mouse::s_pMouse;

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
Input::State    g_state;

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
void Input::Update()
{
    HRESULT hr = S_OK;

    // joystick
    DIJOYSTATE2 joyState;

    if (g_pJoystick)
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
    Log("lX:%d,lY:%d lRx:%d,lRy:%d\n", state.lX, state.lY, state.lRx, state.lRy);
    Log("%.04f, %.04f %.04f,%.04f %.04f\n", g_state.m_padLX, g_state.m_padLY, g_state.m_padRX, g_state.m_padRY, g_state.m_padShoulder);
    #endif

    // keyboard
    g_pKeyboard->Update(g_keyStates);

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
