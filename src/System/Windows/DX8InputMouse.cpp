// props: http://www.rastertek.com/dx11tut13.html

#include "stdafx.h"
#include "System/Windows/DX8InputMouse.h"

IDirectInputDevice8* Mouse::s_pMouse;

Mouse* Mouse::Create(HWND hDlg, LPDIRECTINPUT8 pDirectInput)
{
    HRESULT hres = Init(hDlg, pDirectInput);
    if (FAILED(hres))
        return NULL;

    return new Mouse();
}

HRESULT Mouse::Init(HWND hDlg, LPDIRECTINPUT8 pDirectInput)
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

Mouse::~Mouse()
{
    if (s_pMouse)
    {
        s_pMouse->Unacquire();
        SAFE_RELEASE(s_pMouse);
    }
}

bool Mouse::Update(DIMOUSESTATE& mouseState)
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
