#pragma once
#include "stdafx.h"

class Timer
{
public:
    Timer();

    float Update();

private:
    #ifdef _WINDOWS
    #include "System/Windows/Timer.Windows.h"
    #endif
};
