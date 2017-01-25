#include "stdafx.h"
#include "Tweak/TweakWindow/FloatScroller.h"
#include "Tweak/TweakWindow/TweakControl.h" // bit silly, just for TweakControl::WindowWidth
#include <CommCtrl.h>

static const int CaptionWidth = 40;
static const int EditWidth = 40;
static const int ScrollWidth = TweakControl::WindowWidth - (CaptionWidth + EditWidth + 24);

FloatScroller::FloatScroller(const HWND hWndParent, HINSTANCE hInst, FloatWrapper* floatWrapper, int yOffset, const char* caption)
    :   m_floatWrapper(floatWrapper)
{
    m_hStatic = CreateWindowA(
        "STATIC",
        caption,
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        4, 16 + yOffset,
        CaptionWidth, 20,
        hWndParent,
        NULL,
        hInst,
        NULL);
    assert(m_hStatic);

    m_hEdit = CreateWindowA(
        "EDIT",
        "42",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        CaptionWidth, 16 + yOffset,
        EditWidth, 20,
        hWndParent,
        NULL,
        hInst,
        NULL);

    m_hTrackBar = CreateWindowExA(
        0,
        TRACKBAR_CLASSA,
        "dummy",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        CaptionWidth + EditWidth, 16 + yOffset,
        ScrollWidth, 20,
        hWndParent,
        NULL,
        hInst,
        NULL);
    SendMessage(m_hTrackBar, TBM_SETRANGEMAX, FALSE, ThumbnailMax);
}

FloatScroller::~FloatScroller()
{
    delete m_floatWrapper;
}

void FloatScroller::UpdateEdit()
{
    char buf[64];
    sprintf_s(buf, "%.02f", m_floatWrapper->Get());
    SetWindowTextA(m_hEdit, buf);
}

void FloatScroller::UpdateScrollBar()
{
    float value = m_floatWrapper->Get();

    SendMessage(m_hTrackBar, TBM_SETPOS, TRUE, (DWORD)(value * ThumbnailMax));
}

bool FloatScroller::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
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
                    m_floatWrapper->Set(temp);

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
            float temp = (float)dwPos / (float)ThumbnailMax;

            m_floatWrapper->Set(temp);

            UpdateEdit();
        }
    }

    return false;
}
