#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h" // DEP_TODO: can this go by moving code to cpp?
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
    static const int OffsetForShaderType(ShaderType shaderType)
    {
        switch (shaderType)
        {
        case ShaderType_Vert:
            return Vulkan::MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer;
        case ShaderType_Frag:
            return Vulkan::MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer;
        default:
            assert(false);
        }
        return 0;
    }

    VulkanMaterial(MaterialSetup& materialSetup)
        : Material(materialSetup)
    {
        LogicalDevice& logicalDevice = gVulkan.m_logicalDevice;
        VkDevice vkLogicalDevice = gVulkan.GetVkDevice();
        size_t numSwapIndex = gVulkan.m_swapChain.GetNum();

        m_descriptorSet.Init(vkLogicalDevice, gVulkan.m_descriptorSetLayout[Vulkan::DescriptorSet_Material].Get(), gVulkan.m_descriptorPool[Vulkan::DescriptorSet_Material].Get(), numSwapIndex);

        m_uniformSlots.resize(materialSetup.m_constantBufferSetup.size());

        for (int i = 0; i < materialSetup.m_constantBufferSetup.size(); ++i)
        {
            const ConstantBufferSetup& cbSetup = materialSetup.m_constantBufferSetup[i];
            UniformBufferSlot& ubSlot = m_uniformSlots[i];

            ubSlot.m_id = cbSetup.m_bufferID + OffsetForShaderType(cbSetup.m_shaderType);

            ubSlot.m_dirty.resize(numSwapIndex);
            for (auto& dirty : ubSlot.m_dirty)
                dirty = false;

            ubSlot.m_chain.Init(&logicalDevice, numSwapIndex, cbSetup.m_num);
        }

        // load textures (once!)
        std::vector<ResolvedTexture> resolvedTextures[num_ShaderType];
        for(size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
            LoadTextureArray(materialSetup, (ShaderType)shaderType, materialSetup.m_textures[shaderType], Vulkan::MaxMaterialSamplers_Vert, resolvedTextures[shaderType]);
        SetTextures(materialSetup, resolvedTextures);

        for (size_t swapIndex = 0; swapIndex < numSwapIndex; ++swapIndex)
        {
            // for DescriptorSet indices, see setup of m_materialDescriptorSetLayout in Device::InitDescriptorSetLayout()
            DescriptorSetChain::DescriptorWrites descriptorWrites(m_descriptorSet.Get(swapIndex));

            // textures first: the TextureLoaded() callback may update the uniform buffers
            int offsets[num_ShaderType] = 
            {
                Vulkan::MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture,
                Vulkan::MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture,
            };
                
            for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
                for (size_t textureSlotID = 0; textureSlotID < materialSetup.m_textures[shaderType].size(); ++textureSlotID)
                    WriteTexture((ShaderType)shaderType, materialSetup.m_textures[shaderType][textureSlotID], textureSlotID, offsets[shaderType], descriptorWrites);

            // constant buffers
            for (int i = 0; i < materialSetup.m_constantBufferSetup.size(); ++i)
            {
                const ConstantBufferSetup& cbSetup = materialSetup.m_constantBufferSetup[i];
                UniformBufferSlot& ubSlot = m_uniformSlots[i];

                ubSlot.m_chain.UpdateRaw(&logicalDevice, gVulkan.m_tempCommandBuffer, cbSetup.m_bytes, swapIndex); // TODO: it's insane to flush the temp command buffer in an inner loop
                ubSlot.m_chain.AddDescriptorWrite(descriptorWrites, (int)ubSlot.m_id, swapIndex); // nb. cbSetup.m_bufferID must be set to an internal vulkan id, not good
            }

            // write descriptors
            m_descriptorSet.Write(vkLogicalDevice, descriptorWrites);
        }

        gVulkan.m_allMaterials.push_back(this);
    }

    ~VulkanMaterial()
    {
        std::list<VulkanMaterial*>::iterator iter = std::find(gVulkan.m_allMaterials.begin(), gVulkan.m_allMaterials.end(), this);
        assert(iter != gVulkan.m_allMaterials.end());
        gVulkan.m_allMaterials.erase(iter);

        for (UniformBufferSlot& slot : m_uniformSlots)
            slot.m_chain.Done(&gVulkan.m_logicalDevice);

        for(int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
            for (TextureSlot& slot : m_textureSlots[shaderType])
            {
                delete slot.m_sampler;

                if (slot.m_ownsTexture)
                    delete slot.m_texture;
            }

        m_descriptorSet.Done();
    }

    DescriptorSetChain Get() const { return m_descriptorSet; }

    void* Map(LogicalDevice* logicalDevice, const size_t id)
    {
        UniformBufferSlot* uboSlot = GetUniformBufferSlot(id);
        assert(uboSlot);

        return uboSlot->m_chain.MapStagingBuffer(logicalDevice);
    }

    void Unmap(LogicalDevice* logicalDevice, const size_t id)
    {
        UniformBufferSlot* uboSlot = GetUniformBufferSlot(id);
        assert(uboSlot);

        uboSlot->m_chain.UnmapStagingBuffer(logicalDevice);

        for (auto& dirty : uboSlot->m_dirty)
            dirty = true;
    }

    void UploadIfDirty(LogicalDevice* logicalDevice, const int swapIndex)
    {
        bool anyDirty = false;
        for (UniformBufferSlot& slot : m_uniformSlots)
            if (slot.m_dirty[swapIndex])
                anyDirty = true;

        if (anyDirty)
        {
            DescriptorSetChain::DescriptorWrites descriptorWrites(m_descriptorSet.Get(swapIndex));

            for (UniformBufferSlot& slot : m_uniformSlots)
            {
                if (slot.m_dirty[swapIndex])
                {
                    slot.m_chain.CopyStagingToLive(logicalDevice, gVulkan.m_tempCommandBuffer, swapIndex, true); // TODO: it's insane to flush the temp command buffer in an inner loop
                    slot.m_chain.AddDescriptorWrite(descriptorWrites, (int)slot.m_id, swapIndex); // nb. cbSetup.m_bufferID must be set to an internal vulkan id, not good

                    slot.m_dirty[swapIndex] = false;
                }
            }

            m_descriptorSet.Write(logicalDevice->GetDevice(), descriptorWrites);
        }
    }

private:
    void LoadTextureArray(MaterialSetup& materialSetup, const ShaderType shaderType, const std::vector<MaterialTextureSetup>& textureSetupVec, const size_t limit, std::vector<ResolvedTexture>& resolvedTextures)
    {
        unsigned int requiredSlots = materialSetup.GetRequiredSlots(shaderType);

        if (requiredSlots > 0)
        {
            resolvedTextures.resize(requiredSlots);
            memset(resolvedTextures.data(), 0, resolvedTextures.size() * sizeof(resolvedTextures[0]));

            for (const MaterialTextureSetup& textureSetup : textureSetupVec)
                LoadTexture(materialSetup, shaderType, textureSetup, limit, resolvedTextures);
        }
    }

    void LoadTexture(MaterialSetup& materialSetup, const ShaderType shaderType, const MaterialTextureSetup& textureSetup, const size_t limit, std::vector<ResolvedTexture>& resolvedTextures)
    {
        int loadResult;

        TextureSlot slot;

        slot.m_ownsTexture = (textureSetup.m_existingTexture == nullptr);
        if (textureSetup.m_existingTexture)
            slot.m_texture = (VulkanTexture*)textureSetup.m_existingTexture;
        else
            slot.m_texture = (VulkanTexture*)gVulkan.g_device->CreateTexture(textureSetup, &loadResult);

        slot.m_sampler = (VulkanTextureSampler*)gVulkan.g_device->CreateTextureSampler(textureSetup.m_sampler);

        assertm(textureSetup.m_materialSlotID < limit, "too many material slots. increase MaxMaterialSamplers_X (and cbPerObjectMaterial binding id)?");

        materialSetup.TextureLoaded(textureSetup, slot.m_texture); // MAT_TODO: this is weird. /possibly/ we should expose the textures to the Material and callback there.

        m_textureSlots[shaderType].push_back(slot);

        ResolvedTexture resolved;
        resolved.m_textureSetup = &textureSetup;
        resolved.m_texture = slot.m_texture;
        resolvedTextures[textureSetup.m_materialSlotID] = resolved;
    }

    void WriteTexture(ShaderType shaderType, const MaterialTextureSetup& textureSetup, size_t textureSlotID, int bindingOffset, DescriptorSetChain::DescriptorWrites& descriptorWrites)
    {
        TextureSlot& slot = m_textureSlots[shaderType][textureSlotID];

        descriptorWrites.SetImage(
            bindingOffset + textureSetup.m_materialSlotID,
            slot.m_sampler->m_imageSampler.m_vkSampler,
            slot.m_texture->m_imageView.vkImageView);
    }

    DescriptorSetChain m_descriptorSet;

    struct TextureSlot
    {
        bool                    m_ownsTexture;  // fudge: really these should all be refcounted or use TextureManager
        VulkanTexture*			m_texture;
        VulkanTextureSampler*	m_sampler;
    };
    std::vector<TextureSlot> m_textureSlots[num_ShaderType];

    struct UniformBufferSlot
    {
        size_t                  m_id;
        UniformBufferChain      m_chain;
        std::vector<bool>       m_dirty;
    };
    std::vector<UniformBufferSlot> m_uniformSlots;

    UniformBufferSlot* GetUniformBufferSlot(size_t index)
    {
        for (UniformBufferSlot& slot : m_uniformSlots)
            if (slot.m_id == index)
                return &slot;

        return nullptr;
    }
};

