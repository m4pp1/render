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
    LARGE_INTEGER m_last;
    LARGE_INTEGER m_frequency;
    #elif defined ANDROID
    std::chrono::time_point<std::chrono::system_clock>  m_start;
    #endif
};
