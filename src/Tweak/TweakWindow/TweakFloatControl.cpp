#include "stdafx.h"
#include "Tweak/TweakWindow/TweakFloatControl.h"
#include "DebugUtil/Log.h"
#include <CommCtrl.h>

FloatTweakControl::FloatTweakControl(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var)
    : TweakControl(hInst, hWndParent, y, var)
{
    m_hEdit = CreateWindowA(
        "EDIT",
        "42",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        CaptionWidth, 16,
        EditWidth, 20,
        m_group.m_hWnd,
        NULL,
        hInst,
        NULL);
    
    m_hTrackBar = CreateWindowExA(
        0,
        TRACKBAR_CLASSA,
        "dummy",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        CaptionWidth + EditWidth, 16,
        ScrollWidth, 20,
        m_group.m_hWnd,
        NULL,
        hInst,
        NULL);
    SendMessage(m_hTrackBar, TBM_SETRANGEMAX, FALSE, ThumbnailMax);
}

FloatTweakControl::~FloatTweakControl()
{
}

void FloatTweakControl::UpdateFromVar()
{
    UpdateEdit();
    UpdateScrollBar();
}

void FloatTweakControl::UpdateEdit()
{
    TweakPolledVar<float>* floatVar = (TweakPolledVar<float>*)m_var;
    float value = *floatVar->GetForTweakSystem();

    char buf[64];
    sprintf_s(buf, "%.02f", value);
    SetWindowTextA(m_hEdit, buf);
}

void FloatTweakControl::UpdateScrollBar()
{
    TweakPolledVar<float>* floatVar = (TweakPolledVar<float>*)m_var;
    float value = *floatVar->GetForTweakSystem();

    SendMessage(m_hTrackBar, TBM_SETPOS, TRUE, (DWORD)(value * ThumbnailMax));
}


bool FloatTweakControl::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
{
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
                    TweakPolledVar<float>* floatVar = (TweakPolledVar<float>*)m_var;
                    floatVar->SetFromTweakSystem(temp);

                    UpdateScrollBar();
                }
            }
        }
    }
    else if (message == WM_HSCROLL)
    {
        if ((HWND)lParam == m_hTrackBar)
        {
            DWORD dwPos = (DWORD)SendMessage(m_hTrackBar, TBM_GETPOS, 0, 0);
            float f = (float)dwPos / (float)ThumbnailMax;

            TweakPolledVar<float>* floatVar = (TweakPolledVar<float>*)m_var;
            floatVar->SetFromTweakSystem(f);

            UpdateEdit();
        }
    }

    return false;
}
