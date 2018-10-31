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

class VulkanMaterial : public Material
{
public:
	VulkanMaterial(const MaterialSetup& setup)
		: Material(setup)
	{
		Device* device = Device::sm_device;
		LogicalDevice* logicalDevice = device->m_logicalDevice;
		VkDevice vkLogicalDevice = logicalDevice->GetDevice();
		size_t numSwapIndex = device->m_swapChain->GetNum();

		m_descriptorSet.Init(vkLogicalDevice, device->m_materialDescriptorSetLayout.Get(), device->m_materialDescriptorPool.Get(), numSwapIndex);

        if (setup.m_numFragUniformBytes)
        {
            // TODO: possibly we should make this handle null and init to 0
            // TODO: should we have a uniform buffer per swap index?
            m_fragUniformBuffer.Init(logicalDevice, device->m_tempCommandBuffer, setup.m_fragUniformBytes, setup.m_numFragUniformBytes, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        }

		for (size_t swapIndex = 0; swapIndex < numSwapIndex; ++swapIndex)
		{
			DescriptorSet::DescriptorWrites descriptorWrites(m_descriptorSet.Get(swapIndex));
			// for DescriptorSet indices, see setup of m_materialDescriptorSetLayout in Device::InitDescriptorSetLayout()

			if (setup.m_numFragUniformBytes)
				descriptorWrites.SetUniformBuffer(Device::MaterialDescriptorSetBinding_FragMaterialUniforms, m_fragUniformBuffer.vkBuffer, 0, setup.m_numFragUniformBytes);

			// TODO: m_vertTextures

			for (std::vector<MaterialTextureSetup>::const_iterator iter = setup.m_fragTextures.begin(); iter != setup.m_fragTextures.end(); ++iter)
			{
				const MaterialTextureSetup& textureSetup = *iter;
				int loadResult;

				TextureSlot slot;

				slot.m_texture = (VulkanTexture*)Device::sm_device->CreateTexture(textureSetup, &loadResult);
				slot.m_sampler = (VulkanTextureSampler*)Device::sm_device->CreateTextureSampler(textureSetup.m_sampler);

				descriptorWrites.SetImage(
					Device::MaterialDescriptorSetBinding_FragDiffuseTexture + textureSetup.m_uvSource,
					slot.m_sampler->m_imageSampler.m_vkSampler, 
					slot.m_texture->m_imageView.vkImageView);

				m_slots.push_back(slot);
			}

			m_descriptorSet.Write(vkLogicalDevice, descriptorWrites);
		}
	}
	~VulkanMaterial()
	{
        m_fragUniformBuffer.Done(Device::sm_device->m_logicalDevice);

		for (std::vector<TextureSlot>::iterator iter = m_slots.begin(); iter != m_slots.end(); ++iter)
		{
			delete iter->m_sampler;
			delete iter->m_texture;
		}

		m_descriptorSet.Done();
	}

	DescriptorSet Get() const { return m_descriptorSet; }

	DescriptorSet m_descriptorSet;

	//TODO: Buffer m_vertUniformBuffer;
	Buffer m_fragUniformBuffer; // TODO: i think we need 3 of these too really. really we should share & recycle code uniform buffer code in Device_Vulkan

	struct TextureSlot
	{
		VulkanTexture*			m_texture;
		VulkanTextureSampler*	m_sampler;
	};

	std::vector<TextureSlot> m_slots;
};

Material* Device::CreateMaterial(const MaterialSetup& setup)
{
	/*return new DX11Material(setup);*/return new VulkanMaterial(setup);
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
		m_pipelineLayout, // descriptor sets can be used with any pipeline << feels like we should have a separate layout for materials...
		0, // first set index
		descriptorSets.size(), // number of sets
		descriptorSets.data());
}
