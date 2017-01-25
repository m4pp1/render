#include "stdafx.h"
#include "Tweak/TweakWindow/TweakFloatControl.h"
#include "DebugUtil/Log.h"

FloatTweakControl::FloatTweakControl(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var)
    : TweakControl(hInst, hWndParent, y, var)
{
    // create a float control inside m_hWnd
    m_hEdit = CreateWindowA(
        "EDIT",
        "42",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        40, 16,
        40, 20,
        m_hWnd,
        NULL,
        hInst,
        NULL);
    assert(m_hEdit);

    SetWindowLongPtr(m_hEdit, GWLP_USERDATA, (LONG_PTR)this);
    m_hOldEditWndProc = (WNDPROC)SetWindowLongPtr(m_hEdit, GWLP_WNDPROC, (LONG_PTR)StaticWndProc);
}

FloatTweakControl::~FloatTweakControl()
{
    SetWindowLongPtr(m_hEdit, GWLP_WNDPROC, (LONG_PTR)m_hOldEditWndProc);
}

void FloatTweakControl::UpdateFromVar()
{
    TweakPolledVar<float>* floatVar = (TweakPolledVar<float>*)m_var;
    float value = *floatVar->GetForTweakSystem();

    char buf[64];
    sprintf_s(buf, "%.02f", value);
    SetWindowTextA(m_hEdit, buf);
}

LRESULT FloatTweakControl::StaticWndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    FloatTweakControl* thisPtr = (FloatTweakControl*)GetWindowLongPtr(hWnd, GWLP_USERDATA);
    return thisPtr->WndProc(hWnd, message, wParam, lParam);
}

LRESULT FloatTweakControl::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    Log("FloatTweakControl::WndProc %x\n", message);

    if (hWnd == m_hEdit && message == WM_KEYUP) // EN_UPDATE didn't seem to fire
    {
        char buf[64];
        GetWindowTextA(hWnd, buf, sizeof(buf));

        float temp;
        if (sscanf_s((char*)buf, "%f", &temp) == 1)
        {
            TweakPolledVar<float>* floatVar = (TweakPolledVar<float>*)m_var;
            floatVar->SetFromTweakSystem(temp);
        }
    }

    return CallWindowProc(m_hOldEditWndProc,hWnd, message, wParam, lParam);
}
