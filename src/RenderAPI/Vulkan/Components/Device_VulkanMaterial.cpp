#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Device_Vulkan.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/DescriptorSetChain.h"
#include "RenderAPI/Vulkan/Abstractions/SwapChain.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/UniformBufferChain.h"
#include "RenderAPI/Vulkan/Components/Types/VulkanTexture.h"
#include "RenderAPI/Vulkan/Components/Types/VulkanMaterial.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Material/Material.h"

Material* Device::CreateMaterial(const MaterialSetup& setup)
{
	return new VulkanMaterial(setup);
}

// set pipeline before material
void Device::SetMaterial(Material* material)
{
	VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;
	DescriptorSetChain descriptorSetChain = deviceMaterial->Get();

	/*assert(material);

	for (unsigned int i = 0; i < num_MaterialSlotID; ++i)
	{
	const MaterialSlotData* slotData = material->GetMaterialSlotData((MaterialSlotID)i);

	if (slotData)
	{
	SetPixelShaderResource(i, slotData->m_texture, slotData->m_sampler);
	}
	}*/


	VkDescriptorSet vkGlobalDescriptorSet = gVulkan.m_globalDescriptorSetChain.m_descriptorSets[gVulkan.m_acquiredImageIndex];
	VkDescriptorSet vkMaterialDescriptorSet = descriptorSetChain.m_descriptorSets[gVulkan.m_acquiredImageIndex];
    VkDescriptorSet vkLightingDescriptorSet = gVulkan.m_lightingDescriptorSetChain.m_descriptorSets[gVulkan.m_acquiredImageIndex];

	std::array<VkDescriptorSet, Vulkan::num_DescriptorSet> descriptorSets =
	{
		vkGlobalDescriptorSet,
		vkMaterialDescriptorSet,
        vkLightingDescriptorSet,
	};
    for (int i = 0; i < Vulkan::num_DescriptorSet; ++i)
        assert(descriptorSets[i]);

	gVulkan.m_currCommandBuffer->BindDescriptorSets(
        gVulkan.m_globalPipelineLayout, // descriptor sets can be used with any pipeline << feels like we should have a separate layout for materials...
		0, // first set index
		descriptorSets.size(), // number of sets
		descriptorSets.data());
}
