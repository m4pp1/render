#pragma once
#include "System/Main.h"
#include <Windows.h>

struct WindowsApplicationInitData : ApplicationInitData
{
    HWND        m_hWnd;
    HINSTANCE   m_hInstance;
    int         m_nCmdShow;
};
