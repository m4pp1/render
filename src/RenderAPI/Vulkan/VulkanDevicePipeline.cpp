#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipelineState.h"

extern PipelineStateVariantStack gGlobalPipelineVariantStack;

PipelineState* Device::CreatePipelineState(
    const ResourceName& resourceName,
    const PipelineStateSetup& pipelineStateSetup)
{
    return new VulkanPipelineState(resourceName, pipelineStateSetup);
}

void Device::SetPipelineState(PipelineState* pipelineState)
{
    VulkanPipelineState* devicePipelineState = (VulkanPipelineState*)pipelineState;
    const VulkanPipelineStateVariantData* vulkanVariantData = devicePipelineState->Get(gVulkan.m_currRenderPass, gGlobalPipelineVariantStack);

    gVulkan.m_currCommandBuffer->BindPipeline(vulkanVariantData->m_vkPipeline);
    gVulkan.m_currPipeline = vulkanVariantData;
    gVulkan.m_currMaterial = nullptr; // sanity check, not strictly necessary
}
