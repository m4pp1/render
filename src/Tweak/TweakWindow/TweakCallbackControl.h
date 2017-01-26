#pragma once
#include "stdafx.h"
#include "Tweak/TweakWindow/TweakControl.h"

class TweakCallbackControl : public TweakControl
{
public:
    TweakCallbackControl(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var);

    virtual void UpdateFromVar() {}

private:
    virtual bool WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult);

    HWND m_hButton;
};
