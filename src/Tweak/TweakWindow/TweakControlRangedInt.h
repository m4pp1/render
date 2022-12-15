#pragma once
#include "stdafx.h"
#include "Tweak/TweakWindow/TweakControl.h"

// ranged int derived control
class TweakControlRangedInt : public TweakControl
{
public:
    TweakControlRangedInt(HINSTANCE hInst, HWND hWndParent, HFONT hFont, TweakBase* var);

    virtual void UpdateFromVar();

    virtual void Resize(int clientWidth);
    virtual bool WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult);

private:
    void UpdateAll() { UpdateEdit(); UpdateScrollBar(); }
    void UpdateEdit();
    void UpdateScrollBar();

    int Get() const;
    void Set(const int newVal);
    void GetMinMax(int& minVal, int& maxVal) const;

private:
    HWND m_hStatic;
    HWND m_hEdit;
    HWND m_hTrackBar;
};
