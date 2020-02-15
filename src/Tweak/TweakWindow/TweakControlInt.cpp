// very lazy block copy of TweakControlInt because i think my heart lies with dearimgui now
#include "stdafx.h"
#include "Tweak/TweakWindow/TweakControlInt.h"
#include "Tweak/TweakWindow/TweakWindow.h"

TweakControlInt::TweakControlInt(HINSTANCE hInst, HWND hWndParent, HFONT hFont, TweakBase* var)
    : TweakControl(hInst, hWndParent, hFont, var)
{
    int staticYOffset = (ControlHeight - TweakWindow::FontHeight) / 2;
    HWND hStatic = CreateWindowA(
        "STATIC",
        GetNameTailWithoutComment(var->GetName()).c_str(),
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        BorderX, ControlYOffset + staticYOffset,
        CaptionWidth, ControlHeight,
        m_hWnd,
        NULL,
        hInst,
        NULL);
    assert(hStatic);

    m_hEdit = CreateWindowA(
        "EDIT",
        "42",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        CaptionWidth, ControlYOffset,
        0, ControlHeight,
        m_hWnd,
        NULL,
        hInst,
        NULL);
    assert(m_hEdit);

    SetTip(m_hStatic, GetNameTailComment(var->GetName()));
}

void TweakControlInt::UpdateFromVar()
{
    TweakPolledVar<int>* var = (TweakPolledVar<int>*)m_var;

    char buf[64];
    sprintf_s(buf, "%d", *var->GetForTweakSystem());
    SetWindowTextA(m_hEdit, buf);
}

void TweakControlInt::Resize(int clientWidth)
{
    int editWidth = (clientWidth)-(BorderX + CaptionWidth + BorderX);

    int x = BorderX;
    MoveWindow(m_hStatic,   x, ControlYOffset, CaptionWidth,    ControlHeight, TRUE); x += CaptionWidth;
    MoveWindow(m_hEdit,     x, ControlYOffset, editWidth,       ControlHeight, TRUE);
}

bool TweakControlInt::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
{
    TweakPolledVar<int>* var = (TweakPolledVar<int>*)m_var;

    if (message == WM_COMMAND)
    {
        int notification = HIWORD(wParam);
        int controlId = LOWORD(wParam);

        if ((HWND)lParam == m_hEdit)
        {
            if (notification == EN_UPDATE)
            {
                char buf[64];
                GetWindowTextA(m_hEdit, buf, sizeof(buf));

                int temp;
                if (sscanf_s((char*)buf, "%d", &temp) == 1)
                {
                    var->SetFromTweakSystem(temp);
                }
            }
        }
    }

    return TweakControl::WndProc(hWnd, message, wParam, lParam, lResult);
}
