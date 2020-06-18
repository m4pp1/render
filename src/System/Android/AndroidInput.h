#pragma once
#include "stdafx.h"
#include "System/Input.h"
#include <android_native_app_glue.h>

namespace Input
{
     int32_t onInputEvent(android_app *state, AInputEvent *event);
}