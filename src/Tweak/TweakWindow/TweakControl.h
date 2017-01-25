#pragma once
#include "stdafx.h"
#include "Tweak/TweakVar.h"

class TweakBase;

// a (windows) control which wraps access to the variable
class TweakControl
{
public:
    friend class TweakWindow;

    TweakControl(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var);
    virtual ~TweakControl();

    virtual void UpdateFromVar() = 0;

    TweakBase* GetVar() { return m_var; }

protected:
    TweakBase* m_var;
    HWND m_hWnd;
    HWND m_hStatic;
};
