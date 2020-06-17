#include "stdafx.h"
#include "System/Log.h"
#include <android/log.h>
#include <stdlib.h>

void Log(const char* format, ...)
{
    va_list args;
    va_start(args, format);

    char szBuffer[2048];
    vsnprintf(szBuffer, sizeof(szBuffer), format, args);

    // clearly app name should come from somewhere else
    __android_log_write(ANDROID_LOG_DEBUG, "mappy_render", szBuffer);

    va_end(args);
}
