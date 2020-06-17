#pragma once

#include "System/Main.h"
#include <android/native_window.h>

struct AndroidApplicationInitData : ApplicationInitData
{
    ANativeWindow*  m_nativeWindow;
};
