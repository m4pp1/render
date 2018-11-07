#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/VulkanDeviceTexture.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/DescriptorSetChain.h"
#include "RenderAPI/Vulkan/Abstractions/UniformBufferChain.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Device.h"

class VulkanMaterial : public Material
{
public:
    VulkanMaterial(MaterialSetup& setup)
        : Material(setup)
    {
        LogicalDevice& logicalDevice = gVulkan.m_logicalDevice;
        VkDevice vkLogicalDevice = gVulkan.GetVkDevice();
        size_t numSwapIndex = gVulkan.m_swapChain.GetNum();

        m_descriptorSet.Init(vkLogicalDevice, gVulkan.m_descriptorSetLayout[Vulkan::DescriptorSet_Material].Get(), gVulkan.m_descriptorPool[Vulkan::DescriptorSet_Material].Get(), numSwapIndex);

        if (setup.m_numVertUniformBytes)
            m_vertUniformBuffer.Init(&logicalDevice, numSwapIndex, setup.m_numVertUniformBytes);

        if (setup.m_numFragUniformBytes)
            m_fragUniformBuffer.Init(&logicalDevice, numSwapIndex, setup.m_numFragUniformBytes);

        // load textures (once!)
        for (std::vector<MaterialTextureSetup>::const_iterator iter = setup.m_fragTextures.begin(); iter != setup.m_fragTextures.end(); ++iter)
        {
            const MaterialTextureSetup& textureSetup = *iter;
            int loadResult;

            TextureSlot slot;
            slot.m_texture = (VulkanTexture*)gVulkan.g_device->CreateTexture(textureSetup, &loadResult);
            slot.m_sampler = (VulkanTextureSampler*)gVulkan.g_device->CreateTextureSampler(textureSetup.m_sampler);

            assertm(textureSetup.m_materialSlotID < Vulkan::MaxMaterialSamplers_Frag, "too many material slots. increase MaxMaterialSamplers_Frag (and cbPerObjectMaterial binding id)?");

            setup.TextureLoaded(textureSetup, slot.m_texture); // MAT_TODO: this is weird. /possibly/ we should expose the textures to the Material and callback there.

            m_slots.push_back(slot);
        }

        for (size_t swapIndex = 0; swapIndex < numSwapIndex; ++swapIndex)
        {
            // for DescriptorSet indices, see setup of m_materialDescriptorSetLayout in Device::InitDescriptorSetLayout()
            DescriptorSetChain::DescriptorWrites descriptorWrites(m_descriptorSet.Get(swapIndex));

            // textures first: the TextureLoaded() callback may update the uniform buffers
            // TODO: m_vertTextures
            int textureSlotID = 0;
            for (std::vector<MaterialTextureSetup>::const_iterator iter = setup.m_fragTextures.begin(); iter != setup.m_fragTextures.end(); ++iter, ++textureSlotID)
            {
                const MaterialTextureSetup& textureSetup = *iter;
                TextureSlot& slot = m_slots[textureSlotID];

                descriptorWrites.SetImage(
                    Vulkan::MaterialDescriptorSetBinding_FragFirstMaterialSlotTexture + textureSetup.m_materialSlotID,
                    slot.m_sampler->m_imageSampler.m_vkSampler,
                    slot.m_texture->m_imageView.vkImageView);
            }

            if (setup.m_numVertUniformBytes)
            {
                m_vertUniformBuffer.UpdateRaw(&logicalDevice, gVulkan.m_tempCommandBuffer, setup.m_vertUniformBytes, swapIndex); // TODO: it's insane to flush the temp command buffer in an inner loop
                m_vertUniformBuffer.AddDescriptorWrite(descriptorWrites, Vulkan::MaterialDescriptorSetBinding_VertMaterialUniforms, swapIndex);
            }

            if (setup.m_numFragUniformBytes)
            {
                m_fragUniformBuffer.UpdateRaw(&logicalDevice, gVulkan.m_tempCommandBuffer, setup.m_fragUniformBytes, swapIndex);
                m_fragUniformBuffer.AddDescriptorWrite(descriptorWrites, Vulkan::MaterialDescriptorSetBinding_FragMaterialUniforms, swapIndex);
            }

            m_descriptorSet.Write(vkLogicalDevice, descriptorWrites);
        }
    }

    ~VulkanMaterial()
    {
        m_vertUniformBuffer.Done(&gVulkan.m_logicalDevice);
        m_fragUniformBuffer.Done(&gVulkan.m_logicalDevice);

        for (std::vector<TextureSlot>::iterator iter = m_slots.begin(); iter != m_slots.end(); ++iter)
        {
            delete iter->m_sampler;
            delete iter->m_texture;
        }

        m_descriptorSet.Done();
    }

    DescriptorSetChain Get() const { return m_descriptorSet; }

    DescriptorSetChain m_descriptorSet;

    UniformBufferChain m_vertUniformBuffer;
    UniformBufferChain m_fragUniformBuffer;

    struct TextureSlot
    {
        VulkanTexture*			m_texture;
        VulkanTextureSampler*	m_sampler;
    };

    std::vector<TextureSlot> m_slots;
};

