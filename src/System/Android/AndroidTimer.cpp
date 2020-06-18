#include "stdafx.h"
#include "System/Timer.h"
#include <chrono>

Timer::Timer()
{
    m_start = std::chrono::system_clock::now();
}

float Timer::Update()
{
    std::chrono::time_point<std::chrono::system_clock> end = std::chrono::system_clock::now();
    auto delta = end - m_start;
    float dt = (float)std::chrono::duration_cast<std::chrono::microseconds>(delta).count() / 1000000.0f;

    m_start = end;

    return dt;
}
