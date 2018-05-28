#pragma once
#include "System/Windows/DX8InputVersion.h"

class Joystick
{
public:
    static Joystick* Create(HWND hDlg, LPDIRECTINPUT8 pDirectInput);
    ~Joystick();

    HRESULT Update(DIJOYSTATE2& js);
    void WM_Activate();

private:
    Joystick() {}

    static HRESULT Init(HWND hDlg, LPDIRECTINPUT8 pDirectInput);
    static BOOL CALLBACK EnumJoysticksCallback(const DIDEVICEINSTANCE* pdidInstance, VOID* pContext);
    static BOOL CALLBACK EnumObjectsCallback(const DIDEVICEOBJECTINSTANCE* pdidoi, VOID* pContext);

    struct DI_ENUM_CONTEXT
    {
        DIJOYCONFIG* pPreferredJoyCfg;
        bool bPreferredJoyCfgValid;
    };

    static LPDIRECTINPUTDEVICE8 s_pJoystick;
    static LPDIRECTINPUT8 s_pDirectInput;
};
