#pragma once

#include "System/Application.h"
#include <android/native_window.h>

struct AndroidApplicationInitData : ApplicationInitData
{
    ANativeWindow*  m_nativeWindow;
    int m_borderTop;
    int m_borderBot;
};
