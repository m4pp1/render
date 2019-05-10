#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipeline.h"

PipelineStateVariantStack gGlobalPipelineVariantStack; // little naughty to store this out of gVulkan, but avoids a dep there and a construct and copy here in the general case

PipelineState* Device::CreatePipelineState(
    const ResourceName& resourceName,
    const PipelineStateSetup& pipelineStateSetup)
{
    return new VulkanPipelineState(resourceName, pipelineStateSetup);
}

void Device::PushPipelineStateVariant(const PipelineStateVariant& variant)
{
    gGlobalPipelineVariantStack.Push(variant);
}

void Device::PopPipelineStateVariant()
{
    gGlobalPipelineVariantStack.Pop();
}

void Device::SetPipelineState(PipelineState* pipelineState)
{
    VulkanPipelineState* devicePipelineState = (VulkanPipelineState*)pipelineState;
    const VulkanPipelineStateVariantData* vulkanVariantData = devicePipelineState->Get(gVulkan.m_currRenderPass, gGlobalPipelineVariantStack);

    gVulkan.m_currCommandBuffer->BindPipeline(vulkanVariantData->m_vkPipeline);
    gVulkan.m_currPipeline = vulkanVariantData;
}
