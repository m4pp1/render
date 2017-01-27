#include "stdafx.h"
#include "Tweak/TweakWindow/TweakRangedFloatControl.h"
#include "DebugUtil/Log.h"
#include <CommCtrl.h>

static const int EditWidth = 40;
static const DWORD ThumbnailMax = 0xffff;

TweakRangedFloatControl::TweakRangedFloatControl(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var)
    : TweakControl(hInst, hWndParent, var)
{
    RECT clientRect;
    GetClientRect(hWndParent, &clientRect);

    int ScrollWidth = (clientRect.right - clientRect.left) - (BorderX + CaptionWidth + EditWidth + BorderX);

    m_hStatic = CreateWindowA(
        "STATIC",
        GetNameTail(var->GetName()),
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        BorderX, y,
        CaptionWidth, ControlHeight,
        m_hWnd,
        NULL,
        hInst,
        NULL);
    assert(m_hStatic);

    m_hEdit = CreateWindowA(
        "EDIT",
        "42",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        BorderX + CaptionWidth, y,
        EditWidth, ControlHeight,
        m_hWnd,
        NULL,
        hInst,
        NULL);

    m_hTrackBar = CreateWindowExA(
        0,
        TRACKBAR_CLASSA,
        "dummy",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        BorderX + CaptionWidth + EditWidth, y,
        ScrollWidth, ControlHeight,
        m_hWnd,
        NULL,
        hInst,
        NULL);
    SendMessage(m_hTrackBar, TBM_SETRANGEMAX, FALSE, ThumbnailMax);
}

TweakRangedFloatControl::~TweakRangedFloatControl()
{
}

float TweakRangedFloatControl::Get() const
{
    TweakRangedPolledVar<float, float>* var = (TweakRangedPolledVar<float, float>*)m_var;

    return *var->GetForTweakSystem();
}

void TweakRangedFloatControl::Set(const float newVal)
{
    TweakRangedPolledVar<float, float>* var = (TweakRangedPolledVar<float, float>*)m_var;

    var->SetFromTweakSystem(newVal);
}

void TweakRangedFloatControl::GetMinMax(float& minVal, float& maxVal) const
{
    TweakRangedPolledVar<float, float>* var = (TweakRangedPolledVar<float, float>*)m_var;

    minVal = var->m_min;
    maxVal = var->m_max;
}

void TweakRangedFloatControl::UpdateFromVar()
{
    UpdateEdit();
    UpdateScrollBar();
}

void TweakRangedFloatControl::UpdateEdit()
{
    char buf[64];
    sprintf_s(buf, "%.02f", Get());
    SetWindowTextA(m_hEdit, buf);
}

void TweakRangedFloatControl::UpdateScrollBar()
{
    float value = Get();

    float minVal, maxVal;
    GetMinMax(minVal, maxVal);

    // clamp
    value = max(minVal, min(maxVal, value));

    // scale
    float range = maxVal - minVal;
    float scaledValue = (value - minVal) / range;

    SendMessage(m_hTrackBar, TBM_SETPOS, TRUE, (DWORD)(scaledValue * ThumbnailMax));
}

void TweakRangedFloatControl::Resize()
{
    RECT parentRect;
    GetClientRect(m_hWnd, &parentRect);
    int clientWidth = (parentRect.right - parentRect.left);

    int scrollWidth = (clientWidth)-(BorderX + CaptionWidth + EditWidth + BorderX);

    int x = BorderX;
    MoveWindow(m_hStatic,   x, ControlYOffset, CaptionWidth,    ControlHeight, TRUE); x += CaptionWidth;
    MoveWindow(m_hEdit,     x, ControlYOffset, EditWidth,       ControlHeight, TRUE); x += EditWidth;
    MoveWindow(m_hTrackBar, x, ControlYOffset, scrollWidth,     ControlHeight, TRUE);
}

bool TweakRangedFloatControl::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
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
                    Set(temp);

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
            GetMinMax(minVal, maxVal);

            temp = (temp + minVal) * (maxVal - minVal);

            Set(temp);

            UpdateEdit();
        }
    }

    return TweakControl::WndProc(hWnd, message, wParam, lParam, lResult);
}
