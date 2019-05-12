// types previously in Device.h
// moved out to reduce dependencies on Device.h
#pragma once
#include "stdafx.h"

enum DeviceRenderTargetFormat
{
    DeviceRenderTargetFormat_BackBufferCompatible,
    DeviceRenderTargetFormat_ARGB_Float,
    DeviceRenderTargetFormat_ARGB_U8,
    DeviceRenderTargetFormat_ARGB_U8_Linear,
    DeviceRenderTargetFormat_R_Float,
    DeviceRenderTargetFormat_R_U8_Linear,

    num_DeviceRenderTargetFormat,

    // these could be redefined to _U8 versions if you don't want bloom etc. postprocessing
    DeviceRenderTargetFormat_DefaultColourTarget = DeviceRenderTargetFormat_ARGB_Float,
    DeviceRenderTargetFormat_DefaultMonoTarget = DeviceRenderTargetFormat_R_Float,
};

enum DeviceTopology
{
    DeviceTopology_Points,
    DeviceTopology_TriList,
    DeviceTopology_TriStrip,
    DeviceTopology_LineList,

    num_DeviceTopology
};
