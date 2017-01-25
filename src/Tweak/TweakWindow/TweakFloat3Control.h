#pragma once
#include "stdafx.h"
#include "Tweak/TweakWindow/TweakControl.h"
#include "Tweak/TweakWindow/FloatScroller.h"

// float3 derived control
class TweakFloat3Control : public TweakControl
{
public:
    TweakFloat3Control(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var);
    ~TweakFloat3Control();

    virtual void UpdateFromVar();

private:
    virtual const int GetHeight() const { return GroupHeight * 3; }
    virtual bool WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult);

    FloatScroller m_floatHelperX, m_floatHelperY, m_floatHelperZ;
};
