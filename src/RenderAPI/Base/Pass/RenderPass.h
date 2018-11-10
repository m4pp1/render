#pragma once
#include "stdafx.h"

class RenderPass
{
public:
    virtual ~RenderPass() {}

protected:
    RenderPass(const RenderPass&);
    RenderPass() {}
};