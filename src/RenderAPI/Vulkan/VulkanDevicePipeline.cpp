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
        gVulkan.m_globalPipelineVariantData = *variant;
    else
        gVulkan.m_globalPipelineVariantData = PipelineStateVariant();
}

void Device::SetPipelineState(PipelineState* pipelineState)
{
    VulkanPipelineState* devicePipelineState = (VulkanPipelineState*)pipelineState;
    const VulkanPipelineStateVariantData* variantData = devicePipelineState->Get(gVulkan.m_currRenderPass, gVulkan.m_globalPipelineVariantData);

    gVulkan.m_currCommandBuffer->BindPipeline(variantData->m_vkPipeline);
    gVulkan.m_currPipeline = variantData;
}
