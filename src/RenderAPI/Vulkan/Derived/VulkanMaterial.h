#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Abstractions/UniformBufferChain.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"

class LogicalDevice;
struct DescriptorSetChain;
class VulkanTextureSampler;

class VulkanMaterial : public Material
{
public:
    VulkanMaterial(MaterialSetup& materialSetup);
    ~VulkanMaterial();

    const DescriptorSetChain& Get() const { return m_descriptorSet; }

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

    void UploadIfDirty(LogicalDevice* logicalDevice, const int swapIndex);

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

private:
    void LoadTextureArray(MaterialSetup& materialSetup, const ShaderType shaderType, const std::vector<MaterialTextureSetup>& textureSetupVec, const size_t limit, std::vector<ResolvedTexture>& resolvedTextures);
    void LoadTexture(MaterialSetup& materialSetup, const ShaderType shaderType, const MaterialTextureSetup& textureSetup, const size_t limit, std::vector<ResolvedTexture>& resolvedTextures);
    void WriteTexture(ShaderType shaderType, const MaterialTextureSetup& textureSetup, size_t swapIndex, size_t textureSlotID, int bindingOffset, DescriptorSetChain::DescriptorWrites& descriptorWrites);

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

