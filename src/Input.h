#pragma once
#include "stdafx.h"

namespace Input
{
    void Init(HWND hMainWnd);
    void Done();

    void Update(float& lx, float& ly, float &rx, float& ry);
    bool Pressed(int key);
}
