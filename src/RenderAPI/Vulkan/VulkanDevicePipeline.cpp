#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipeline.h"

PipelineStateVariant gGlobalPipelineVariantData; // little naughty to store this out of gVulkan, but avoids a dep there and a construct and copy here in the general case

PipelineState* Device::CreatePipelineState(
    const ResourceName& resourceName,
    const PipelineStateSetup& pipelineStateSetup)
{
    return new VulkanPipelineState(resourceName, pipelineStateSetup);
}

void Device::SetPipelineStateVariant(const PipelineStateVariant* variant)
{
    if (variant)
        gGlobalPipelineVariantData = *variant;
    else
        gGlobalPipelineVariantData = PipelineStateVariant();
}

void Device::SetPipelineState(PipelineState* pipelineState)
{
    VulkanPipelineState* devicePipelineState = (VulkanPipelineState*)pipelineState;
    const VulkanPipelineStateVariantData* variantData = devicePipelineState->Get(gVulkan.m_currRenderPass, gGlobalPipelineVariantData);

    gVulkan.m_currCommandBuffer->BindPipeline(variantData->m_vkPipeline);
    gVulkan.m_currPipeline = variantData;
}
