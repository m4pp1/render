#include "stdafx.h"
#include "Device.h"
#include "Material/MaterialSetup.h"
#include "Material/Material.h"
#include "SDK/Vulkan/Abstractions/LogicalDevice.h"
#include "SDK/Vulkan/Abstractions/DescriptorSet.h"
#include "SDK/Vulkan/Abstractions/SwapChain.h"
#include "SDK/Vulkan/Abstractions/CommandBuffer.h"
#include "SDK/Vulkan/Abstractions/UniformBuffer.h"
#include "SDK/Vulkan/DeviceTypes/VulkanTexture.h"
#include "SDK/Vulkan/DeviceTypes/VulkanMaterial.h"

Material* Device::CreateMaterial(const MaterialSetup& setup)
{
	return new VulkanMaterial(setup);
}

// set pipeline before material
void Device::SetMaterial(Material* material)
{
	VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;
	DescriptorSet descriptorSet = deviceMaterial->Get();

	/*assert(material);

	for (unsigned int i = 0; i < num_MaterialSlotID; ++i)
	{
	const MaterialSlotData* slotData = material->GetMaterialSlotData((MaterialSlotID)i);

	if (slotData)
	{
	SetPixelShaderResource(i, slotData->m_texture, slotData->m_sampler);
	}
	}*/


	VkDescriptorSet vkGlobalDescriptorSet = m_globalDescriptorSet.m_descriptorSets[m_acquiredImageIndex];
	VkDescriptorSet vkMaterialDescriptorSet = descriptorSet.m_descriptorSets[m_acquiredImageIndex];

	std::array<VkDescriptorSet, 2> descriptorSets =
	{
		vkGlobalDescriptorSet,
		vkMaterialDescriptorSet
	};
	m_currCommandBuffer->BindDescriptorSets(
		m_globalPipelineLayout, // descriptor sets can be used with any pipeline << feels like we should have a separate layout for materials...
		0, // first set index
		descriptorSets.size(), // number of sets
		descriptorSets.data());
}
