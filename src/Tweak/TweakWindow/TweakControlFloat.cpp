#include "stdafx.h"
#include "Tweak/TweakWindow/TweakControlFloat.h"
#include "Tweak/TweakWindow/TweakWindow.h"

TweakControlFloat::TweakControlFloat(HINSTANCE hInst, HWND hWndParent, HFONT hFont, TweakBase* var)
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

void TweakControlFloat::UpdateFromVar()
{
    TweakPolledVar<float>* var = (TweakPolledVar<float>*)m_var;

    char buf[64];
    sprintf_s(buf, "%.03f", *var->GetForTweakSystem()); // TODO: really this should be configurable, consistently with TweakControlRangedFloat::UpdateEdit()
    SetWindowTextA(m_hEdit, buf);
}

void TweakControlFloat::Resize(int clientWidth)
{
    int editWidth = (clientWidth)-(BorderX + CaptionWidth + BorderX);

    int x = BorderX;
    MoveWindow(m_hStatic,   x, ControlYOffset, CaptionWidth,    ControlHeight, TRUE); x += CaptionWidth;
    MoveWindow(m_hEdit,     x, ControlYOffset, editWidth,       ControlHeight, TRUE);
}

bool TweakControlFloat::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
{
    TweakPolledVar<float>* var = (TweakPolledVar<float>*)m_var;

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

                float temp;
                if (sscanf_s((char*)buf, "%f", &temp) == 1)
                {
                    var->SetFromTweakSystem(temp);
                }
            }
        }
    }

    return TweakControl::WndProc(hWnd, message, wParam, lParam, lResult);
}
