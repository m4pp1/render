#pragma once
#include "stdafx.h"
#include "Tweak/TweakVar.h"
#include "Tweak/TweakWindow/Subclass.h"

class TweakBase;

// a (windows) control which wraps access to the variable
class TweakControl : public SubclassContainer
{
public:
    friend class TweakWindow;

    TweakControl(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var, int height); // TODO: really passing the height in is insane
    virtual ~TweakControl();

    virtual void UpdateFromVar() = 0;

    TweakBase* GetVar() { return m_var; }

    const int GetHeight() const { return m_height; }

    static const int WindowWidth = 256;
    static const int GroupHeight = 40;

protected:
    virtual bool WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult) { return false; }

    TweakBase* m_var;
    int m_height;
    Subclass m_group;
};
