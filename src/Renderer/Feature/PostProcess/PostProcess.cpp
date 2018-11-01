#include "stdafx.h"
#include "Renderer/Feature/PostProcess/PostProcess.h"

// often simpler to debug shaders with this enabled. normally however, we should be using back buffer compatible (generally not float)
#define DEBUG_FORCE_FLOAT_POST_PROCESSING

const Device::RenderTargetFormat PostProcess::GetFormat() const
{
#ifdef DEBUG_FORCE_FLOAT_POST_PROCESSING
    return Device::RenderTargetFormat_ARGB_Float;
#else
    return Device::RenderTargetFormat_BackBufferCompatible;
#endif
}
