#include "stdafx.h"
#include "Tweak/TweakWindow/TweakControlCallback.h"

TweakControlCallback::TweakControlCallback(HINSTANCE hInst, HWND hWndParent, HFONT hFont, TweakBase* var)
    :   TweakControl(hInst, hWndParent, hFont, var)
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

    SetTip(m_hButton, GetNameTailComment(var->GetName()));
}

void TweakControlCallback::Resize(int clientWidth)
{
    int buttonWidth = (clientWidth)-(BorderX + BorderX);

    MoveWindow(m_hButton, BorderX, ControlYOffset, buttonWidth, ControlHeight, TRUE);
}

bool TweakControlCallback::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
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
