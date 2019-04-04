// stdafx.cpp : source file that includes just the standard includes
// render.pch will be the pre-compiled header
// stdafx.obj will contain the pre-compiled type information

#include "stdafx.h"

// TODO: reference any additional headers you need in STDAFX.H
// and not in this file

#ifdef NDEBUG
#else
void _assertm(const wchar_t* file, unsigned int line, const char* expr, const char* format, ...)
{
    const size_t BufferSize = 4096;

    char vbuffer[BufferSize];
    va_list args;
    va_start(args, format);
    _vsnprintf_s(vbuffer, sizeof(vbuffer), format, args);
    va_end(args);

    char fbuffer[BufferSize];
    strcpy_s(fbuffer, expr);
    strcat_s(fbuffer, " - ");
    strcat_s(fbuffer, vbuffer);

    wchar_t wbuffer[BufferSize];
    mbstowcs_s(NULL, wbuffer, fbuffer, ARRAY_SIZE(wbuffer));

    // hack for vulkan error messages, which significantly exceed 255 characters ;P
    if (wcslen(wbuffer) > 255)
        OutputDebugStringW(wbuffer);

    _wassert(wbuffer, file, line);
}
#endif
