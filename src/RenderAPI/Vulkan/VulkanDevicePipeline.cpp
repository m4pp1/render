#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/VulkanDevicePipeline.h"

PipelineState* Device::CreatePipelineState(
    const ResourceName& resourceName,
    const PipelineStateSetup& pipelineStateSetup)
{
	return new VulkanPipelineState(
		gVulkan.GetVkDevice(),
        resourceName,
        gVulkan.m_globalPipelineLayout,
		gVulkan.m_vkGlobalRenderPass,
		&gVulkan.m_swapChain,
        pipelineStateSetup);
}

void Device::SetPipelineState(PipelineState* pipelineState)
{
	VulkanPipelineState* devicePipelineState = (VulkanPipelineState*)pipelineState;
	VkPipeline vkPipeline = devicePipelineState->Get();

	gVulkan.m_currCommandBuffer->BindPipeline(vkPipeline);
	gVulkan.m_currPipeline = vkPipeline;
}
