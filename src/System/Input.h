#pragma once
#include "stdafx.h"

struct ApplicationInitData;

#ifndef _WINDOWS
    #define VK_LEFT           0x25
    #define VK_UP             0x26
    #define VK_RIGHT          0x27
    #define VK_DOWN           0x28
    #define VK_SHIFT          0x10
#endif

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

        float               m_mouseHomX;   // homogenous coordinates
        float               m_mouseHomY;
        int                 m_mouseMoveX;
        int                 m_mouseMoveY;
        int                 m_mouseWheel;
        int                 m_mouseButtons;
    };

    void                    Init(const ApplicationInitData& initData);

    void                    PreMessageLoopUpdate();
    void                    Update(float dt);
    void                    EndFrame();

    const State&            GetState();

    bool                    Held(int key);
    bool                    Pressed(int key);
    bool                    Released(int key);

    void                    Done();
}
