#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipeline.h"

PipelineState* Device::CreatePipelineState(
    const ResourceName& resourceName,
    const PipelineStateSetup& pipelineStateSetup)
{
    return new VulkanPipelineState(resourceName, pipelineStateSetup);
}

void Device::SetPipelineStateVariant(const PipelineStateVariant* variant)
{
    if (variant)
        gVulkan.m_currPipelineVariant = *variant;
    else
        gVulkan.m_currPipelineVariant = PipelineStateVariant();
}

void Device::SetPipelineState(PipelineState* pipelineState)
{
    VulkanPipelineState* devicePipelineState = (VulkanPipelineState*)pipelineState;
    VkPipeline vkPipeline = devicePipelineState->Get(gVulkan.m_currRenderPass, gVulkan.m_currPipelineVariant);

    gVulkan.m_currCommandBuffer->BindPipeline(vkPipeline);
    gVulkan.m_currPipeline = vkPipeline;
    devicePipelineState->PopulateDebugVars(gVulkan.m_currPipelineDebugVars);
}
