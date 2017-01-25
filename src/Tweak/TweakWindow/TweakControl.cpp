#include "stdafx.h"
#include "Tweak/TweakWindow/TweakControl.h"
#include "Tweak/TweakWindow/TweakWindow.h"

TweakControl::TweakControl(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var, int height)
    : m_var(var)
    , m_height(height)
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
        parentClientRect.right - parentClientRect.left - borderX, m_height,
        hWndParent,
        NULL,
        hInst,
        NULL));
}

TweakControl::~TweakControl()
{
    DestroyWindow(m_group.m_hWnd);
}

