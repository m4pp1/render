// nasty block-copied version of TweakControlRangedFloat
// kept maths float where possible and added a roundf() to better handle 'click on scrollbar'

#include "stdafx.h"
#include "Tweak/TweakWindow/TweakControlRangedInt.h"
#include "Tweak/TweakWindow/TweakWindow.h"
#include "System/Log.h"
#include <CommCtrl.h>

static const int EditWidth = 40;
static const DWORD ThumbnailMax = 0xffff;

TweakControlRangedInt::TweakControlRangedInt(HINSTANCE hInst, HWND hWndParent, HFONT hFont, TweakBase* var)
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

int TweakControlRangedInt::Get() const
{
    TweakRangedPolledVar<int, int>* var = (TweakRangedPolledVar<int, int>*)m_var;

    return *var->GetForTweakSystem();
}

void TweakControlRangedInt::Set(const int newVal)
{
    TweakRangedPolledVar<int, int>* var = (TweakRangedPolledVar<int, int>*)m_var;

    var->SetFromTweakSystem(newVal);
}

void TweakControlRangedInt::GetMinMax(int& minVal, int& maxVal) const
{
    TweakRangedPolledVar<int, int>* var = (TweakRangedPolledVar<int, int>*)m_var;

    minVal = var->m_min;
    maxVal = var->m_max;
}

void TweakControlRangedInt::UpdateFromVar()
{
    UpdateEdit();
    UpdateScrollBar();
}

void TweakControlRangedInt::UpdateEdit()
{
    char buf[64];
    sprintf_s(buf, "%d", Get());
    SetWindowTextA(m_hEdit, buf);

    //Log("UpdateEdit(%d)\n", Get());
}

void TweakControlRangedInt::UpdateScrollBar()
{
    int value = Get();

    int minVal, maxVal;
    GetMinMax(minVal, maxVal);

    // clamp
    value = std::max(minVal, std::min(maxVal, value));

    // scale
    float range = (float)maxVal - (float)minVal;
    float scaledValue = (value - minVal) / range;

    //Log("UpdateScrollBar(%.02f)\n", scaledValue);

    SendMessage(m_hTrackBar, TBM_SETPOS, TRUE, (DWORD)(scaledValue * ThumbnailMax));
}

void TweakControlRangedInt::Resize(int clientWidth)
{
    int scrollWidth = (clientWidth)-(BorderX + CaptionWidth + EditWidth + BorderX);

    int x = BorderX;
    MoveWindow(m_hStatic,   x, ControlYOffset, CaptionWidth,    ControlHeight, TRUE); x += CaptionWidth;
    MoveWindow(m_hEdit,     x, ControlYOffset, EditWidth,       ControlHeight, TRUE); x += EditWidth;
    MoveWindow(m_hTrackBar, x, ControlYOffset, scrollWidth,     ControlHeight, TRUE);
}

bool TweakControlRangedInt::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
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

                int temp;
                if (sscanf_s((char*)buf, "%d", &temp) == 1)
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
            float oldTemp = temp;

            int minVal, maxVal;
            GetMinMax(minVal, maxVal);
            float fMinVal = float(minVal);
            float fMaxVal = float(maxVal);

            temp = fMinVal + (temp * (fMaxVal - fMinVal));
            temp = roundf(temp);

            //Log("WM_HSCROLL %.03f -> %.03f\n", oldTemp, temp);
            Set((int)temp);

            UpdateEdit();
        }
    }

    return TweakControl::WndProc(hWnd, message, wParam, lParam, lResult);
}
