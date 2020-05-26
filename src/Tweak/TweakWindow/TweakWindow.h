#pragma once
#include "stdafx.h"

class TweakBase;
class TweakControl;
class TweakGroup;
struct ApplicationInitData;

// current ui implementation
// TODO: abstract this into a 'global listener' or similar, so we can have network versions etc
class TweakWindow
{
public:
    TweakWindow(const ApplicationInitData& initData);
    ~TweakWindow();

    void Register(TweakBase* var);
    void Unregister(TweakBase* var);

    void NotifyChangedExternally(TweakBase* var);

    static TweakWindow* Get() { return m_instance; } // try to minimise use of this
    HFONT GetFont() { return m_hFont; }

    void ToggleShow();
    void ReShowNoActivate();
    void MainWnd_Move(HWND hMainWnd, WORD x, WORD y);

    void Reposition();

    void SetGroupOpen(const std::string& name, bool open);
    bool IsGroupOpen(const std::string& name);

    HBITMAP GetGroupOpenBitmap(const bool open) const { return m_groupOpenBitmap[open ? 1 : 0]; }

    static void ReportLastError(const LPTSTR lpszFunction);

    static const int FontHeight = 13;

private:
    void LoadOpenGroups();

    TweakControl* CreateControl(TweakBase* var, HWND hWndParent, int y);

    static LRESULT CALLBACK StaticWndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);

    void RealculateScrollBar();
    void HandleScroll(int requestType, int thumbVal);

    static const char* OpenGroupsFilename;
    static const int WindowWidth = 256;
    static TweakWindow* m_instance;

    HWND m_hWnd;
    HINSTANCE m_hInst;
    HFONT m_hFont;
    TweakGroup* m_root;
    HBITMAP m_groupOpenBitmap[2];
    int m_lastHeight;

    typedef std::map<std::string, bool> OpenGroupMap;
    OpenGroupMap m_openGroups;
};
