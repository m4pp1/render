#include "stdafx.h"
#include "System/Timer.h"

Timer::Timer()
{
    QueryPerformanceFrequency(&m_frequency);
    QueryPerformanceCounter(&m_last);
}

float Timer::Update()
{
    LARGE_INTEGER curr;
    QueryPerformanceCounter(&curr);

    LARGE_INTEGER elapsed;
    elapsed.QuadPart = curr.QuadPart - m_last.QuadPart;

    // update last
    m_last = curr;

    // per sample code in https://msdn.microsoft.com/en-us/library/windows/desktop/dn553408(v=vs.85).aspx
    elapsed.QuadPart *= 1000000;
    elapsed.QuadPart /= m_frequency.QuadPart;

    // get time in microseconds (us)
    double microSeconds = (double)elapsed.QuadPart;

    // convert to seconds
    return float(microSeconds / 1000000.0);
}
