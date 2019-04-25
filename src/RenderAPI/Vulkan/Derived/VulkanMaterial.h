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

    void* Map(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id);
    void Unmap(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id);

    void Bind();

private:
    void LoadTextureArray(MaterialSetup& materialSetup, const ShaderType shaderType, const std::vector<MaterialTextureSetup>& textureSetupVec, const size_t limit);
    void WriteTexture(const TextureSlot& slot, size_t swapIndex, int bindingIndex, DescriptorSetChain::DescriptorWrites& descriptorWrites);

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

    void UploadIfDirty(LogicalDevice* logicalDevice, const int swapIndex, CommandBuffer* commandBuffer);

    DescriptorSetChain m_descriptorSet;

    struct UniformBufferSlot
    {
        size_t                  m_id;
        char*                   m_hostCurrData; // to async upload we need staging+device per swapIndex, but we also need a master host copy to use as a source. though see UniformBufferChain header comment
        UniformBufferChain      m_chain;
        std::vector<bool>       m_dirty;
    };
    std::vector<UniformBufferSlot> m_uniformSlots;

    UniformBufferSlot* GetUniformBufferSlot(ShaderType shaderType, size_t index)
    {
        index += OffsetForShaderType(shaderType);

        for (UniformBufferSlot& slot : m_uniformSlots)
            if (slot.m_id == index)
                return &slot;

        return nullptr;
    }
};

