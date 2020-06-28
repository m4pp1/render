// props: http://www.rastertek.com/dx11tut13.html

#include "stdafx.h"
#include "System/Windows/DX8InputKeyboard.h"
#include "System/Log.h"

IDirectInputDevice8* Keyboard::s_pKeyboard;

Keyboard* Keyboard::Create(HWND hDlg, LPDIRECTINPUT8 pDirectInput)
{
    HRESULT hres = Init(hDlg, pDirectInput);
    if (!s_pKeyboard) // only return null if creating the device failed. if acquire failed, we can reacquire later
        return NULL;

    return new Keyboard(hDlg);
}

HRESULT Keyboard::Init(HWND hDlg, LPDIRECTINPUT8 pDirectInput)
{
    HRESULT hres = pDirectInput->CreateDevice(GUID_SysKeyboard, &s_pKeyboard, NULL);
    if (FAILED(hres))
    {
        assertm(false, "CreateDevice() falied");
        return hres;
    }

    hres = s_pKeyboard->SetDataFormat(&c_dfDIKeyboard);
    if (FAILED(hres))
    {
        assertm(false, "SetDataFormat() failed");
        return hres;
    }

    hres = s_pKeyboard->SetCooperativeLevel(hDlg, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
    if (FAILED(hres))
    {
        assertm(false, "SetCooperativeLevel() failed");
        return hres;
    }

    hres = s_pKeyboard->Acquire();
    if (FAILED(hres))
    {
        Log("Keyboard Acquire() failed, will try later\n");
        return hres;
    }

    return hres;
}

Keyboard::~Keyboard()
{
    if (s_pKeyboard)
    {
        HRESULT hres = s_pKeyboard->Unacquire();
        if (hres != S_OK)
            Log("Keyboard Unacquire() failed\n");
        SAFE_RELEASE(s_pKeyboard);
    }
}

bool Keyboard::Update(KeyboardState& keyboardState, const bool doAcquireLogging)
{
    KeyboardState dikState;

    memset(keyboardState, 0, sizeof(keyboardState));

    if (InternalUpdate(dikState, doAcquireLogging))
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
            keyboardState[VK_SHIFT] = dikState[DIK_RSHIFT];

        return true;
    }

    return false;
}

bool Keyboard::InternalUpdate(KeyboardState& keyboardState, const bool doAcquireLogging)
{
    HRESULT hres = s_pKeyboard->GetDeviceState(sizeof(keyboardState), (LPVOID)&keyboardState);
    if (FAILED(hres))
    {
        if ((hres == DIERR_INPUTLOST) || (hres == DIERR_NOTACQUIRED))
        {
            if (doAcquireLogging)
                Log("Keyboard lost - attempting reacquire\n");

            hres = s_pKeyboard->Acquire();

            if (doAcquireLogging)
                Log("result %p\n", hres);
        }

        return false;
    }

    return true;
}

// tbh callers shouldn't be using VK_ either, we should add enums to System/Input.
// see http://www.kbdedit.com/manual/low_level_vk_list.html
int Keyboard::DikToVK(int dik)
{
#define HANDLE_ASCII(dik) case DIK_##dik: return #dik[0];
    switch (dik)
    {
        HANDLE_ASCII(Q);
        HANDLE_ASCII(W);
        HANDLE_ASCII(E);
        HANDLE_ASCII(R);
        HANDLE_ASCII(T);
        HANDLE_ASCII(Y);
        HANDLE_ASCII(U);
        HANDLE_ASCII(I);
        HANDLE_ASCII(O);
        HANDLE_ASCII(P);

        HANDLE_ASCII(A);
        HANDLE_ASCII(S);
        HANDLE_ASCII(D);
        HANDLE_ASCII(F);
        HANDLE_ASCII(G);
        HANDLE_ASCII(H);
        HANDLE_ASCII(J);
        HANDLE_ASCII(K);
        HANDLE_ASCII(L);

        HANDLE_ASCII(Z);
        HANDLE_ASCII(X);
        HANDLE_ASCII(C);
        HANDLE_ASCII(V);
        HANDLE_ASCII(B);
        HANDLE_ASCII(N);
        HANDLE_ASCII(M);

        HANDLE_ASCII(0);
        HANDLE_ASCII(1);
        HANDLE_ASCII(2);
        HANDLE_ASCII(3);
        HANDLE_ASCII(4);
        HANDLE_ASCII(5);
        HANDLE_ASCII(6);
        HANDLE_ASCII(7);
        HANDLE_ASCII(8);
        HANDLE_ASCII(9);

    case DIK_SPACE:     return VK_SPACE;

    case DIK_TAB:       return VK_TAB;

    case DIK_UP:        return VK_UP;
    case DIK_DOWN:      return VK_DOWN;
    case DIK_LEFT:      return VK_LEFT;
    case DIK_RIGHT:     return VK_RIGHT;

    case DIK_NUMPAD0:   return VK_NUMPAD0;
    case DIK_NUMPAD1:   return VK_NUMPAD1;
    case DIK_NUMPAD2:   return VK_NUMPAD2;
    case DIK_NUMPAD3:   return VK_NUMPAD3;
    case DIK_NUMPAD4:   return VK_NUMPAD4;
    case DIK_NUMPAD5:   return VK_NUMPAD5;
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
