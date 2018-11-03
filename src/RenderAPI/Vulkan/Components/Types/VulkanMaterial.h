#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/DescriptorSetChain.h"
#include "RenderAPI/Vulkan/Abstractions/UniformBufferChain.h"
#include "RenderAPI/Core/Debug/ResourceName.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Device.h"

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

        m_descriptorSet.Init(vkLogicalDevice, device->m_descriptorSetLayout[Device::DescriptorSet_Material].Get(), device->m_descriptorPool[Device::DescriptorSet_Material].Get(), numSwapIndex);

        if (setup.m_numFragUniformBytes)
        {
            m_fragUniformBuffer.Init(logicalDevice, numSwapIndex, setup.m_numFragUniformBytes);

            // TODO: this is a pretty crummy initial fill
            for (size_t swapIndex = 0; swapIndex < numSwapIndex; ++swapIndex)
                m_fragUniformBuffer.UpdateRaw(logicalDevice, setup.m_fragUniformBytes, swapIndex);
        }

        for (size_t swapIndex = 0; swapIndex < numSwapIndex; ++swapIndex)
        {
            DescriptorSetChain::DescriptorWrites descriptorWrites(m_descriptorSet.Get(swapIndex));
            // for DescriptorSet indices, see setup of m_materialDescriptorSetLayout in Device::InitDescriptorSetLayout()

            if (setup.m_numFragUniformBytes)
                m_fragUniformBuffer.AddDescriptorWrite(descriptorWrites, Device::MaterialDescriptorSetBinding_FragMaterialUniforms, swapIndex);

            // TODO: m_vertTextures

            for (std::vector<MaterialTextureSetup>::const_iterator iter = setup.m_fragTextures.begin(); iter != setup.m_fragTextures.end(); ++iter)
            {
                const MaterialTextureSetup& textureSetup = *iter;
                int loadResult;

                TextureSlot slot;

                slot.m_texture = (VulkanTexture*)Device::sm_device->CreateTexture(textureSetup, &loadResult);
                slot.m_sampler = (VulkanTextureSampler*)Device::sm_device->CreateTextureSampler(textureSetup.m_sampler);

                assertm(textureSetup.m_materialSlotID < Device::MaxMaterialSamplers_Frag, "too many material slots. increase MaxMaterialSamplers_Frag (and cbPerObjectMaterial binding id)?");
                descriptorWrites.SetImage(
                    Device::MaterialDescriptorSetBinding_FragFirstMaterialSlotTexture + textureSetup.m_materialSlotID,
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

    DescriptorSetChain Get() const { return m_descriptorSet; }

    DescriptorSetChain m_descriptorSet;

    //TODO: Buffer m_vertUniformBuffer;
    UniformBufferChain m_fragUniformBuffer;

    struct TextureSlot
    {
        VulkanTexture*			m_texture;
        VulkanTextureSampler*	m_sampler;
    };

    std::vector<TextureSlot> m_slots;
};

