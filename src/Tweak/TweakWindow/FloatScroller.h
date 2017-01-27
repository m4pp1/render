#pragma once
#include "stdafx.h"
#include "Tweak/TweakVar.h"

// FloatScroller needs to be able to get and set the individual floats (eg. of a DirectX::XMFLOAT3)
// and also call the setter with a single updated value (for it to call the callback on the entire type)
class FloatWrapper
{
public:
    virtual void GetMinMax(float& minVal, float& maxVal) = 0;
    virtual float Get() = 0;
    virtual void Set(float val) = 0;
};

// helper class which creates and manages the controls required to adjust the FloatWrapper value
class FloatScroller
{
public:
    FloatScroller(const HWND hWndParent, HINSTANCE hInst, FloatWrapper* floatWrapper, int y, int h, const char* caption);
    ~FloatScroller();

    void UpdateAll() { UpdateEdit(); UpdateScrollBar(); }
    void UpdateEdit();
    void UpdateScrollBar();

    void Resize(HWND hWndParent, int controlYOffset, int controlHeight);
    bool WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult);

private:
    static const DWORD ThumbnailMax = 0xffff;

    HWND m_hStatic;
    HWND m_hEdit;
    HWND m_hTrackBar;

    FloatWrapper* m_floatWrapper;
};
