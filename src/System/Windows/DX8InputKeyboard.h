#pragma once
#include "System/Windows/DX8InputVersion.h"

class Keyboard
{
public:
    static const int NumKeys = 256;
    typedef byte KeyboardState[NumKeys];

    static Keyboard* Create(HWND hDlg, LPDIRECTINPUT8 pDirectInput);
    ~Keyboard();

    bool Update(KeyboardState& keyboardState, const bool doAcquireLogging);

private:
    Keyboard(HWND hDlg) : m_hDlg(hDlg) {}

    static HRESULT Init(HWND hDlg, LPDIRECTINPUT8 pDirectInput);
    bool InternalUpdate(KeyboardState& keyboardState, const bool doAcquireLogging);
    int DikToVK(int dik);

    HWND m_hDlg;

    static IDirectInputDevice8* s_pKeyboard;
};
