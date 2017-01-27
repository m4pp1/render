#pragma once
#include "stdafx.h"

#include "Tweak/TweakWindow/TweakControl.h"

class TweakControlBool : public TweakControl
{
public:
    TweakControlBool(HINSTANCE hInst, HWND hWndParent, HFONT hFont, TweakBase* var);

    virtual void UpdateFromVar();

    virtual void Resize(int clientWidth);
    virtual bool WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult);

private:
    HWND m_hStatic;
    HWND m_hButton;
};