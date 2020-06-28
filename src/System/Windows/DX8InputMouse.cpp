// props: http://www.rastertek.com/dx11tut13.html

#include "stdafx.h"
#include "System/Windows/DX8InputMouse.h"
#include "System/Log.h"

IDirectInputDevice8* Mouse::s_pMouse;

Mouse* Mouse::Create(HWND hDlg, LPDIRECTINPUT8 pDirectInput)
{
    HRESULT hres = Init(hDlg, pDirectInput);
    if (!s_pMouse) // only return null if creating the device failed. if acquire failed, we can reacquire later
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
    {
        Log("Mouse Acquire() failed, will try later\n");
        return hres;
    }

    return hres;
}

Mouse::~Mouse()
{
    if (s_pMouse)
    {
        HRESULT hres = s_pMouse->Unacquire();
        if (hres != S_OK)
            Log("Mouse Unacquire() failed\n");
        SAFE_RELEASE(s_pMouse);
    }
}

bool Mouse::Update(DIMOUSESTATE& mouseState, const bool doAcquireLogging)
{
    HRESULT hres = s_pMouse->GetDeviceState(sizeof(mouseState), (LPVOID)&mouseState);
    if (FAILED(hres))
    {
        if ((hres == DIERR_INPUTLOST) || (hres == DIERR_NOTACQUIRED))
        {
            if (doAcquireLogging)
                Log("Mouse lost - attempting reacquire\n");

            hres = s_pMouse->Acquire();

            if (doAcquireLogging)
                Log("result %p\n", hres);
        }

        return false;
    }

    // TODO: maintain mouse x/y by adding m_mouseState.IX/IY deltas and clamp to screen/window size

    return true;
}
