#pragma once
#include "stdafx.h"
#include "Tweak/TweakWindow/TweakControl.h"

// float derived control
class FloatTweakControl : public TweakControl
{
public:
    FloatTweakControl(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var);
    ~FloatTweakControl();

    virtual void UpdateFromVar();

private:
    static LRESULT StaticWndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);

    HWND m_hEdit;
    WNDPROC m_hOldEditWndProc;
};
