#pragma once
#include "stdafx.h"
#include "Tweak/TweakWindow/TweakControl.h"

// ranged float derived control
class TweakRangedFloatControl : public TweakControl
{
public:
    TweakRangedFloatControl(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var);
    ~TweakRangedFloatControl();

    virtual void UpdateFromVar();

    virtual void Resize(int clientWidth);
    virtual bool WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult);

private:
    void UpdateAll() { UpdateEdit(); UpdateScrollBar(); }
    void UpdateEdit();
    void UpdateScrollBar();

    float Get() const;
    void Set(const float newVal);
    void GetMinMax(float& minVal, float& maxVal) const;

private:
    HWND m_hStatic;
    HWND m_hEdit;
    HWND m_hTrackBar;
};
