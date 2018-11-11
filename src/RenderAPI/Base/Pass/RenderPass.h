#pragma once
#include "stdafx.h"

enum BakedRenderPass
{
    BakedRenderPass_SingleDefaultAndResolve,

    BakedRenderPass_Default,
    BakedRenderPass_Resolve,

    num_BakedRenderPass
};

class RenderPass
{
public:
    virtual ~RenderPass() {}

protected:
    RenderPass(const RenderPass&);
    RenderPass() {}
};