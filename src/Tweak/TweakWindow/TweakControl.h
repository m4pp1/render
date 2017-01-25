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

    TweakControl(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var);
    virtual ~TweakControl();

    virtual void UpdateFromVar() = 0;

    TweakBase* GetVar() { return m_var; }

    static const int WindowWidth = 256;
    static const int CaptionWidth = 40;
    static const int EditWidth = 40;
    static const int ScrollWidth = WindowWidth - (CaptionWidth + EditWidth + 24);

protected:
    virtual bool WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult) { return false; }

    TweakBase* m_var;
    Subclass m_group;
    HWND m_hStatic;
};
