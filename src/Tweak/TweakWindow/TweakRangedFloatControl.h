#pragma once
#include "stdafx.h"
#include "Tweak/TweakWindow/TweakControl.h"
#include "Tweak/TweakWindow/FloatScroller.h"

// ranged float derived control
class TweakRangedFloatControl : public TweakControl
{
public:
    TweakRangedFloatControl(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var);
    ~TweakRangedFloatControl();

    virtual void UpdateFromVar();

private:
    virtual bool WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult);

    FloatScroller m_floatHelper;
};
