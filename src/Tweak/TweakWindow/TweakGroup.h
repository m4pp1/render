#pragma once
#include "stdafx.h"

class TweakBase;
class TweakControl;

class TweakGroup
{
public:
    TweakGroup(HINSTANCE hInst, HWND hWndParent, HFONT hFont, const std::string& parentName, const char* name);
    ~TweakGroup();

    TweakGroup* BuildPathTo(const char* fullName);
    HWND GetHWND() { return m_hWnd; }
    void AddTweakControl(TweakControl* control) { m_controls.push_back(control); }

    void RemoveTweakVar(TweakBase* var);

    TweakControl* FindControlForTweakVar(TweakBase* var);

    int Reposition();

private:
    static void RegisterWindowClass(HINSTANCE hInst);
    static LRESULT CALLBACK StaticWndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);
    bool WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult);

    void RemoveTweakVar(TweakBase* var, const char* name);
    int Reposition(int startY, int indent);

private:
    static const TCHAR* m_className;
    static bool m_isRegistered;

    static const int GroupIndent = 4;
    static const int ControlIndent = 4;

    static const int BorderSize = 4;
    static const int CaptionHeight = 15;
    static const int PostCaptionGap = -1;
    static const int PreControlsGap = 8;
    static const int InterControlGap = 2;

private:
    std::string m_name;
    std::string m_fullName;
    HINSTANCE m_hInst;
    HFONT m_hFont;
    HWND m_hWnd;
    HWND m_hCollapseButton;
    bool m_open;

    std::vector<TweakGroup*> m_children;
    std::vector<TweakControl*> m_controls;
};
