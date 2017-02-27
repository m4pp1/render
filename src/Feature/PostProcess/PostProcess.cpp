#include "stdafx.h"
#include "Feature/PostProcess/PostProcess.h"

const Device::RenderTargetFormat PostProcess::GetFormat() const
{
    return Device::RenderTargetFormat_BackBufferCompatible;
}
