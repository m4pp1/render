#pragma once
#include "stdafx.h"
#include "Tweak/TweakSystem/TweakVar.h"

class TweakBase;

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
    
    static int GetHeight() { return ControlTotalHeight; }

    virtual void Resize(int clientWidth) {}
    virtual bool WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult);

protected:
    const char* GetNameTail(const char* name);
    std::string GetNameTailWithoutComment(const char* name);
    std::string GetNameTailComment(const char* name);
    
protected:
    static const int BorderSize = 4;

    static const int ControlYOffset = 2;
    static const int ControlHeight = 16;
    static const int ControlYBorder = 2;
    static const int ControlTotalHeight = ControlYBorder + ControlYOffset + ControlHeight + ControlYBorder;

    static const int BorderX = 4;
    static const int CaptionWidth = 60;

    void SetTip(HWND hWnd, const std::string& text);

private:
    static void RegisterWindowClass(HINSTANCE hInst);
    static LRESULT CALLBACK StaticWndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);

    static const char* m_className;
    static bool m_isRegistered;

protected:
    TweakBase* m_var;
    HFONT m_hFont;
    HWND m_hWnd;
    HWND m_hToolTipWnd;
};
