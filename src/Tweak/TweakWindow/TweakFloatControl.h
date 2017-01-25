#pragma once
#include "stdafx.h"
#include "Tweak/TweakWindow/TweakControl.h"
#include "Tweak/TweakWindow/FloatScroller.h"

// float derived control
class TweakFloatControl : public TweakControl
{
public:
    TweakFloatControl(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var);
    ~TweakFloatControl();

    virtual void UpdateFromVar();

private:
    virtual bool WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult);

    FloatScroller m_floatHelper;
};
