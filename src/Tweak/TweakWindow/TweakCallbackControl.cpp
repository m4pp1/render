#include "stdafx.h"
#include "Tweak/TweakWindow/TweakCallbackControl.h"

TweakCallbackControl::TweakCallbackControl(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var)
    :   TweakControl(hInst, hWndParent, var)
{
    RECT parentClientRect;
    GetClientRect(hWndParent, &parentClientRect);

    int borderX = GetSystemMetrics(SM_CXBORDER);
    m_hButton = CreateWindowA(
        "BUTTON",
        var->GetName(),
        WS_VISIBLE | WS_GROUP | WS_CHILD/* | BS_GROUPBOX*/,
        parentClientRect.left + borderX, ControlYOffset,
        parentClientRect.right - parentClientRect.left - borderX, ControlHeight,
        m_hWnd,
        NULL,
        hInst,
        NULL);
}

bool TweakCallbackControl::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
{
    if (message == WM_COMMAND)
    {
        if ( (HWND)lParam == m_hButton && HIWORD(wParam) == BN_CLICKED)
        {
            m_var->NotifyChangedByTweakSystem();
        }
    }

    return TweakControl::WndProc(hWnd, message, wParam, lParam, lResult);
}
