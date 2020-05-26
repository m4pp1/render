#pragma once
#include "stdafx.h"

struct ApplicationInitData;

namespace Input
{
    struct State
    {
        static const int    MouseButtonL = 1;
        static const int    MouseButtonR = 2;

        float               m_padLX;
        float               m_padLY;
        float               m_padRX;
        float               m_padRY;
        float               m_padShoulder;

        int                 m_mouseMoveX;
        int                 m_mouseMoveY;
        int                 m_mouseWheel;
        int                 m_mouseButtons;
    };

    void                    WM_Create(HWND hMainWnd);
    void                    Init(const ApplicationInitData& initData);

    void                    PreMessageLoopUpdate();
    void                    Update(float dt);

    const State&            GetState();

    bool                    Held(int key);
    bool                    Pressed(int key);
    bool                    Released(int key);

    void                    Done();
}
