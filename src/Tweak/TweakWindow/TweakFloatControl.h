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
    static const DWORD ThumbnailMax = 0xffff;

    void UpdateEdit();
    void UpdateScrollBar();

    virtual bool WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult);
    HWND m_hEdit;
    HWND m_hTrackBar;
};
