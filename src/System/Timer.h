#pragma once
#include "stdafx.h"

#ifdef ANDROID
#include <chrono>
#endif

class Timer
{
public:
    Timer();

    float Update();

private:
    #if defined _WINDOWS
    #include "System/Windows/Timer.Windows.h"
    #elif defined ANDROID
    std::chrono::time_point<std::chrono::system_clock>  m_start;
    #endif
};
