#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipelineState.h"


extern PipelineStateVariantStack g_globalPipelineVariantStack;

PipelineState* Device::_CreatePipelineState(const ResourceName& resourceName, const PipelineStateSetup& pipelineStateSetup)
{
    return new VulkanPipelineState(resourceName, pipelineStateSetup);
}

void Device::SetPipelineState(PipelineState* pipelineState)
{
    VulkanPipelineState* devicePipelineState = (VulkanPipelineState*)pipelineState;
    const VulkanPipelineStateVariantData* vulkanVariantData = devicePipelineState->Get(gVulkan.m_currRenderPass, g_globalPipelineVariantStack);

    if (gVulkan.UseStateCaching)
    {
        if (gVulkan.m_lastState.m_pipelineVariant == vulkanVariantData)
            return;
        else
            gVulkan.m_lastState.m_pipelineVariant = vulkanVariantData;
    }

    gVulkan.m_currCommandBuffer->BindPipeline(vulkanVariantData->m_vkPipeline);
    gVulkan.m_currPipeline = vulkanVariantData;
}
