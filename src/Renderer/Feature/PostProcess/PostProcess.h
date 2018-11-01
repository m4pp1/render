#include "stdafx.h"
#pragma once

#include "RenderAPI/Device.h" // for Device::RenderTargetFormat

class Device;
class Texture;

// any effect which requires other inputs should have them set by additional accessors
class PostProcess
{
public:
    friend PostProcessStack;

    PostProcess() : m_enabled(true) {}
    virtual ~PostProcess() {}

    virtual const Device::RenderTargetFormat GetFormat() const;
    virtual const char* GetName() const = 0;
    virtual bool ShouldBeRendered(Device* device) const { return m_enabled; } // nb. derived classes have their logic first, then fallback to calling this class
    virtual void Render(Device* device, Texture* source, Texture* target) = 0;

private:
    bool m_enabled;
};
