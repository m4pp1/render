#pragma once
#include "stdafx.h"
#include "Tweak/TweakVar.h"
#include "Tweak/TweakWindow/Subclass.h"

class TweakBase;

// TODO: move me
const char* GetNameTail(const char* name);

// a (windows) control which wraps access to the variable
class TweakControl
{
public:
    friend class TweakWindow;

    TweakControl(HINSTANCE hInst, HWND hWndParent, HFONT hFont, TweakBase* var);
    virtual ~TweakControl();

    virtual void UpdateFromVar() = 0;

    TweakBase* GetVar() { return m_var; }
    HWND GetHWND() const { return m_hWnd; }
    int GetHeight() const { return ControlTotalHeight; }

    static const int WindowWidth = 256;
    //static const int GroupHeight = 40;
    static const int BorderSize = 4;
    
    static const int ControlYOffset = 2;
    static const int ControlHeight = 16;
    static const int ControlYBorder = 2;
    static const int ControlTotalHeight = ControlYBorder + ControlYOffset + ControlHeight + ControlYBorder;

    virtual void Resize(int clientWidth) {}
    virtual bool WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult);

protected:
    static const int BorderX = 4;
    static const int CaptionWidth = 60;

    static const char* m_className;
    static bool m_isRegistered;

    static void RegisterClass(HINSTANCE hInst);
    static LRESULT CALLBACK StaticWndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);

    TweakBase* m_var;
    HFONT m_hFont;
    HWND m_hWnd;
};
