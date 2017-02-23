#pragma once
#include "stdafx.h"

namespace Input
{
    struct State
    {
        float   m_padLX;
        float   m_padLY;
        float   m_padRX;
        float   m_padRY;

        int     m_mouseMoveX;
        int     m_mouseMoveY;
        int     m_mouseButtons;
    };

    void            Init(HWND hMainWnd);

    void            Update();

    const State&    GetState();
    bool            Pressed(int key);

    void            Done();
}
