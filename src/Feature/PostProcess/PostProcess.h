#include "stdafx.h"
#pragma once

#include "Device.h" // for Device::RenderTargetFormat

class Device;
class Texture;

// any effect which requires other inputs should have them set by additional accessors
class PostProcess
{
public:
    virtual ~PostProcess() {}

    virtual const Device::RenderTargetFormat GetFormat() const;
    virtual const char* GetName() const = 0;
    virtual bool ShouldBeRendered(Device* device) const { return true; } // nb. tweakable checked BEFORE this (ie. elsewhere)
    virtual void Render(Device* device, Texture* source, Texture* target) = 0;
};
