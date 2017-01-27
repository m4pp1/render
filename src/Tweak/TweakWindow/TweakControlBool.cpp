#include "stdafx.h"
#include "Tweak/TweakWindow/TweakControlBool.h"
#include "Tweak/TweakWindow/TweakWindow.h"

static const int EditWidth = 190;

TweakControlBool::TweakControlBool(HINSTANCE hInst, HWND hWndParent, HFONT hFont, TweakBase* var)
    : TweakControl(hInst, hWndParent, hFont, var)
{
    int staticYOffset = (ControlHeight - TweakWindow::FontHeight) / 2;
    HWND hStatic = CreateWindowA(
        "STATIC",
        GetNameTail(var->GetName()),
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        BorderX, ControlYOffset + staticYOffset,
        CaptionWidth, ControlHeight,
        m_hWnd,
        NULL,
        hInst,
        NULL);
    assert(hStatic);

    m_hButton = CreateWindowA(
        "BUTTON",
        "42",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        CaptionWidth, ControlYOffset,
        EditWidth, ControlHeight,
        m_hWnd,
        NULL,
        hInst,
        NULL);
    assert(m_hButton);
}

void TweakControlBool::UpdateFromVar()
{
    TweakPolledVar<bool>* var = (TweakPolledVar<bool>*)m_var;

    SendMessage(m_hButton, BM_SETCHECK, *var->GetForTweakSystem() ? BST_CHECKED : BST_UNCHECKED, 0);
}

void TweakControlBool::Resize(int clientWidth)
{
    int editWidth = (clientWidth)-(BorderX + CaptionWidth + BorderX);

    int x = BorderX;
    MoveWindow(m_hStatic, x, ControlYOffset, CaptionWidth, ControlHeight, TRUE); x += CaptionWidth;
    MoveWindow(m_hButton, x, ControlYOffset, editWidth, ControlHeight, TRUE);
}

bool TweakControlBool::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
{
    TweakPolledVar<bool>* var = (TweakPolledVar<bool>*)m_var;

    if (message == WM_COMMAND)
    {
        int notification = HIWORD(wParam);
        int controlId = LOWORD(wParam);

        if ((HWND)lParam == m_hButton && HIWORD(wParam) == BN_CLICKED)
        {
            bool checked = SendMessage(m_hButton, BM_GETCHECK, 0, 0) == BST_CHECKED;

            var->SetFromTweakSystem(checked);
        }
    }

    return TweakControl::WndProc(hWnd, message, wParam, lParam, lResult);
}
