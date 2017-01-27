#include "stdafx.h"
#include "Tweak/TweakWindow/FloatScroller.h"
#include "Tweak/TweakWindow/TweakControl.h" // bit silly, just for TweakControl::WindowWidth
#include <CommCtrl.h>

static const int CaptionX = 4;
static const int CaptionWidth = 60;
static const int EditWidth = 40;

FloatScroller::FloatScroller(const HWND hWndParent, HINSTANCE hInst, FloatWrapper* floatWrapper, int y, int h, const char* caption)
    :   m_floatWrapper(floatWrapper)
{
    RECT clientRect;
    GetClientRect(hWndParent, &clientRect);

    int ScrollWidth = (clientRect.right - clientRect.left) - (CaptionX + CaptionWidth + EditWidth + CaptionX);

    m_hStatic = CreateWindowA(
        "STATIC",
        caption,
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        CaptionX, y,
        CaptionWidth, h,
        hWndParent,
        NULL,
        hInst,
        NULL);
    assert(m_hStatic);

    m_hEdit = CreateWindowA(
        "EDIT",
        "42",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        CaptionX + CaptionWidth, y,
        EditWidth, h,
        hWndParent,
        NULL,
        hInst,
        NULL);

    m_hTrackBar = CreateWindowExA(
        0,
        TRACKBAR_CLASSA,
        "dummy",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        CaptionX + CaptionWidth + EditWidth, y,
        ScrollWidth, h,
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

    float minVal, maxVal;
    m_floatWrapper->GetMinMax(minVal, maxVal);

    // clamp
    value = max(minVal, min(maxVal, value));

    // scale
    float range = maxVal - minVal;
    float scaledValue = (value - minVal) / range;

    SendMessage(m_hTrackBar, TBM_SETPOS, TRUE, (DWORD)(scaledValue * ThumbnailMax));
}

void FloatScroller::Resize(HWND hWndParent, int controlYOffset, int controlHeight)
{
    RECT parentRect;
    GetClientRect(hWndParent, &parentRect);
    int width = (parentRect.right - parentRect.left);

    int scrollWidth = (width) - (CaptionX + CaptionWidth + EditWidth + CaptionX); // captionX is border

    MoveWindow(m_hStatic,   CaptionX, controlYOffset, CaptionWidth, controlHeight, TRUE);
    MoveWindow(m_hEdit,     CaptionX + CaptionWidth, controlYOffset, EditWidth, controlHeight, TRUE);
    MoveWindow(m_hTrackBar, CaptionX + CaptionWidth + EditWidth, controlYOffset, scrollWidth, controlHeight, TRUE);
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

            float minVal, maxVal;
            m_floatWrapper->GetMinMax(minVal, maxVal);

            temp = (temp + minVal) * (maxVal - minVal);

            m_floatWrapper->Set(temp);

            UpdateEdit();
        }
    }

    return false;
}
