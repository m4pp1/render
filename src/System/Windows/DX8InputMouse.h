#pragma once
#include "System/Windows/DX8InputVersion.h"

class Mouse
{
public:
    static Mouse* Create(HWND hDlg, LPDIRECTINPUT8 pDirectInput);
    ~Mouse();

    bool Update(DIMOUSESTATE& mouseState, const bool doAcquireLogging);

private:
    static HRESULT Init(HWND hDlg, LPDIRECTINPUT8 pDirectInput);
    static IDirectInputDevice8* s_pMouse;
};
