#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/VulkanDevicePipeline.h"

PipelineState* Device::CreatePipelineState(
    const ResourceName& resourceName,
    const ShaderCode* vertexCode,
	const ShaderCode* fragmentCode,
	const LightingConfig* overrideLightingConfig,
	const VertexLayout* vertexLayout,
	const Topology topology,
	const RasteriserStateSetup& rasterization,
	const DepthStencilStateSetup& depthStencil,
	const BlendStateSetup& blend)
{
	return new VulkanPipelineState(
		gVulkan.GetVkDevice(),
        resourceName,
        gVulkan.m_globalPipelineLayout,
		gVulkan.m_renderPass,
		&gVulkan.m_swapChain,
		(VulkanShaderCode*)vertexCode, (VulkanShaderCode*)fragmentCode, overrideLightingConfig,
        vertexLayout,
		topology,
		rasterization,
		depthStencil,
		blend);
}

void Device::SetPipelineState(PipelineState* pipelineState)
{
	VulkanPipelineState* devicePipelineState = (VulkanPipelineState*)pipelineState;
	VkPipeline vkPipeline = devicePipelineState->Get();

	gVulkan.m_currCommandBuffer->BindPipeline(vkPipeline);
	gVulkan.m_currPipeline = vkPipeline;
}
