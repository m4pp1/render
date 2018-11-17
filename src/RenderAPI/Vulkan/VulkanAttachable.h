#pragma once
#include "stdafx.h"

class LogicalDevice;
class SwapChain;

class VulkanAttachable
{
public:
    virtual void Attached(LogicalDevice* logicalDevice, const SwapChain& swapChain) = 0;
    virtual void Detached(LogicalDevice* logicalDevice) = 0;
    
    // crowbarred in too
    virtual void Render() {}
};