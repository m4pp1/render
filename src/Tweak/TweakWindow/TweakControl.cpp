#include "stdafx.h"
#include "Tweak/TweakWindow/TweakControl.h"
#include "Tweak/TweakWindow/TweakWindow.h"

TweakControl::TweakControl(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var)
    : m_var(var)
{
    const char* varName = m_var->m_name.c_str();

    RECT parentClientRect;
    GetClientRect(hWndParent, &parentClientRect);

    int borderX = GetSystemMetrics(SM_CXBORDER);
    m_group.Init(this, CreateWindowA(
        "BUTTON",
        varName,
        WS_VISIBLE | WS_GROUP | WS_CHILD | BS_GROUPBOX,
        parentClientRect.left + borderX, y,
        parentClientRect.right - parentClientRect.left - borderX, GroupHeight,
        hWndParent,
        NULL,
        hInst,
        NULL));
}

TweakControl::~TweakControl()
{
    DestroyWindow(m_group.m_hWnd);
}

bool TweakControl::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
{
    switch (message)
    {
    case WM_PARENTNOTIFY:
        // send font to child
        if (LOWORD(wParam) == WM_CREATE)
        {
            HFONT hFont = (HFONT)SendMessage(m_group.m_hWnd, WM_GETFONT, 0, 0);
            SendMessage((HWND)lParam, WM_SETFONT, (WPARAM)hFont, 0);
        }
    }

    return false;
}
