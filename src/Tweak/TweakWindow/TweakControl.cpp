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
        parentClientRect.right - parentClientRect.left - borderX, TweakWindow::GroupHeight,
        hWndParent,
        NULL,
        hInst,
        NULL));

    /*
    m_hStatic = CreateWindowA(
    "STATIC",
    "Value:",
    WS_CHILD | WS_VISIBLE | SS_LEFT,
    4, 16,
    40, 20,
    m_hWnd,
    NULL,
    hInst,
    NULL);
    assert(m_hStatic);
    */
}

TweakControl::~TweakControl()
{
    DestroyWindow(m_group.m_hWnd);
}

