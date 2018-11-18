// confusing: this class is derived externally, rather than internally
// so probably doesn't belong in Base/
// not really happy with any of this, but it's a start

#pragma once
#include "stdafx.h"

class Device;
class RenderPass;

class PostProcess
{
public:
    virtual ~PostProcess() {}

    virtual void Attach(Device* device, const bool isFinal, RenderPass* input) = 0;
    virtual void Detach(Device* device) = 0;
    virtual void Render(Device* device, const uint32_t swapIndex) = 0;

    RenderPass* GetFirstRenderPass() { return m_renderPass; }

protected:
    RenderPass* m_renderPass;
};