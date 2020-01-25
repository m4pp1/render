#include "stdafx.h"
#include "System/Windows/DX8InputJoystick.h"

bool                    g_bFilterOutXinputDevices = false;

LPDIRECTINPUTDEVICE8    Joystick::s_pJoystick = nullptr;
LPDIRECTINPUT8          Joystick::s_pDirectInput = nullptr;

Joystick* Joystick::Create(HWND hDlg, LPDIRECTINPUT8 pDirectInput)
{
    HRESULT hres = Init(hDlg, pDirectInput);
    if (FAILED(hres))
        return NULL;

    return new Joystick();
}

HRESULT Joystick::Init(HWND hDlg, LPDIRECTINPUT8 pDirectInput)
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
        return S_FALSE;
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

Joystick::~Joystick()
{
    // Unacquire the device one last time just in case 
    // the app tried to exit while the device is still acquired.
    if (s_pJoystick)
        s_pJoystick->Unacquire();

    // Release any DirectInput objects.
    SAFE_RELEASE(s_pJoystick);
}

HRESULT Joystick::Update(DIJOYSTATE2& js)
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

void Joystick::WM_Activate()
{
    // clunky bit of joystick code
    if (s_pJoystick)
    {
        // Make sure the device is acquired, if we are gaining focus.
        s_pJoystick->Acquire();
    }
}

BOOL CALLBACK Joystick::EnumJoysticksCallback(const DIDEVICEINSTANCE* pdidInstance,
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

BOOL CALLBACK Joystick::EnumObjectsCallback(const DIDEVICEOBJECTINSTANCE* pdidoi, VOID* pContext)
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
