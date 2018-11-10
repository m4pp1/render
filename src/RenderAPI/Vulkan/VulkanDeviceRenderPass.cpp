#include "stdafx.h"
#include "RenderAPI/Vulkan/VulkanDeviceRenderPass.h"

RenderPass* Device::CreateRenderPass(const ResourceName& debugName, const RenderTargetFormat renderTargetFormat)
{
    return new VulkanExtraRenderPass(debugName.m_text);
}

void Device::BeginPass(RenderPass* renderPass)
{
}

void Device::EndPass(RenderPass* renderPass)
{

}