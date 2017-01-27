#include "stdafx.h"
#include "Tweak/TweakWindow/TweakFloatControl.h"

static const int EditWidth = 190;

TweakFloatControl::TweakFloatControl(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var)
    : TweakControl(hInst, hWndParent, var)
{
    HWND hStatic = CreateWindowA(
        "STATIC",
        GetNameTail(var->GetName()),
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        BorderX, ControlYOffset,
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
        EditWidth, ControlHeight,
        m_hWnd,
        NULL,
        hInst,
        NULL);
    assert(m_hEdit);
}

void TweakFloatControl::UpdateFromVar()
{
    TweakPolledVar<float>* var = (TweakPolledVar<float>*)m_var;

    char buf[64];
    sprintf_s(buf, "%.02f", *var->GetForTweakSystem());
    SetWindowTextA(m_hEdit, buf);
}

void TweakFloatControl::Resize()
{
    RECT parentRect;
    GetClientRect(m_hWnd, &parentRect);
    int clientWidth = (parentRect.right - parentRect.left);

    int editWidth = (clientWidth)-(BorderX + CaptionWidth + BorderX);

    int x = BorderX;
    MoveWindow(m_hStatic,   x, ControlYOffset, CaptionWidth,    ControlHeight, TRUE); x += CaptionWidth;
    MoveWindow(m_hEdit,     x, ControlYOffset, editWidth,       ControlHeight, TRUE);
}

bool TweakFloatControl::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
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
