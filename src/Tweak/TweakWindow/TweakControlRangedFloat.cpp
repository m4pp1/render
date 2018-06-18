#include "stdafx.h"
#include "Tweak/TweakWindow/TweakControlRangedFloat.h"
#include "Tweak/TweakWindow/TweakWindow.h"
#include "DebugUtil/Log.h"
#include <CommCtrl.h>

static const int EditWidth = 40;
static const DWORD ThumbnailMax = 0xffff;

TweakControlRangedFloat::TweakControlRangedFloat(HINSTANCE hInst, HWND hWndParent, HFONT hFont, TweakBase* var)
    : TweakControl(hInst, hWndParent, hFont, var)
{
    RECT clientRect;
    GetClientRect(hWndParent, &clientRect);

    int ScrollWidth = (clientRect.right - clientRect.left) - (BorderX + CaptionWidth + EditWidth + BorderX);

    int staticYOffset = (ControlHeight - TweakWindow::FontHeight) / 2;
    m_hStatic = CreateWindowA(
        "STATIC",
        GetNameTailWithoutComment(var->GetName()).c_str(),
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        BorderX, ControlYOffset + staticYOffset,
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
        BorderX + CaptionWidth, ControlYOffset,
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
        BorderX + CaptionWidth + EditWidth, ControlYOffset,
        ScrollWidth, ControlHeight,
        m_hWnd,
        NULL,
        hInst,
        NULL);
    SendMessage(m_hTrackBar, TBM_SETRANGEMAX, FALSE, ThumbnailMax);

    SetTip(m_hStatic, GetNameTailComment(var->GetName()));
}

float TweakControlRangedFloat::Get() const
{
    TweakRangedPolledVar<float, float>* var = (TweakRangedPolledVar<float, float>*)m_var;

    return *var->GetForTweakSystem();
}

void TweakControlRangedFloat::Set(const float newVal)
{
    TweakRangedPolledVar<float, float>* var = (TweakRangedPolledVar<float, float>*)m_var;

    var->SetFromTweakSystem(newVal);
}

void TweakControlRangedFloat::GetMinMax(float& minVal, float& maxVal) const
{
    TweakRangedPolledVar<float, float>* var = (TweakRangedPolledVar<float, float>*)m_var;

    minVal = var->m_min;
    maxVal = var->m_max;
}

void TweakControlRangedFloat::UpdateFromVar()
{
    UpdateEdit();
    UpdateScrollBar();
}

void TweakControlRangedFloat::UpdateEdit()
{
    char buf[64];
    sprintf_s(buf, "%.02f", Get());
    SetWindowTextA(m_hEdit, buf);
}

void TweakControlRangedFloat::UpdateScrollBar()
{
    float value = Get();

    float minVal, maxVal;
    GetMinMax(minVal, maxVal);

    // clamp
    value = std::max(minVal, std::min(maxVal, value));

    // scale
    float range = maxVal - minVal;
    float scaledValue = (value - minVal) / range;

    SendMessage(m_hTrackBar, TBM_SETPOS, TRUE, (DWORD)(scaledValue * ThumbnailMax));
}

void TweakControlRangedFloat::Resize(int clientWidth)
{
    int scrollWidth = (clientWidth)-(BorderX + CaptionWidth + EditWidth + BorderX);

    int x = BorderX;
    MoveWindow(m_hStatic,   x, ControlYOffset, CaptionWidth,    ControlHeight, TRUE); x += CaptionWidth;
    MoveWindow(m_hEdit,     x, ControlYOffset, EditWidth,       ControlHeight, TRUE); x += EditWidth;
    MoveWindow(m_hTrackBar, x, ControlYOffset, scrollWidth,     ControlHeight, TRUE);
}

bool TweakControlRangedFloat::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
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

            temp = minVal + (temp * (maxVal - minVal));

            Set(temp);

            UpdateEdit();
        }
    }

    return TweakControl::WndProc(hWnd, message, wParam, lParam, lResult);
}
