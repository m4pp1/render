#include "stdafx.h"
#include "System/Log.h"

void Log(const char* format, ...)
{
    const size_t bufSz = 2048;

    va_list args;
    va_start(args, format);

    int nBuf;
    char szBuffer[bufSz];
    nBuf = _vsnprintf_s(szBuffer, bufSz - 1, format, args);

    ::OutputDebugStringA(szBuffer);

    va_end(args);
}
