#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Util/VulkanOptionalUpdatePerFrameBuffer.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"

class LogicalDevice;
struct DescriptorSetChain;
class VulkanTextureSampler;
class VulkanStructuredBuffer;

class VulkanMaterial : public Material
{
public:
    VulkanMaterial(const MaterialSetup& materialSetup, const MaterialSlots& materialSlots);
    ~VulkanMaterial();

    const DescriptorSetChain& Get() const { return m_descriptorSet; }

    void* MapUniformBuffer(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id);
    void UnmapUniformBuffer(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id);

    void* MapStorageBuffer(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id);
    void UnmapStorageBuffer(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id);

    void Bind();

private:
    void WriteTexture(const MaterialSlot& slot, size_t swapIndex, int bindingIndex, DescriptorSetChain::DescriptorWrites& descriptorWrites);

    static const int UniformOffsetForShaderType(ShaderType shaderType)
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

    static const int StorageOffsetForShaderType(ShaderType shaderType)
    {
        switch (shaderType)
        {
        case ShaderType_Vert:
            return Vulkan::MaterialDescriptorSetBinding_FirstVertMaterialStorageBuffer;
        case ShaderType_Frag:
            return Vulkan::MaterialDescriptorSetBinding_FirstFragMaterialStorageBuffer;
        default:
            assert(false);
        }
        return 0;
    }

    void UploadIfDirty(LogicalDevice* logicalDevice, const int swapIndex);

    DescriptorSetChain m_descriptorSet;

    //
    struct UniformBufferSlot
    {
        size_t                              m_id;
        VulkanOptionalUpdatePerFrameBuffer  m_buffer;
    };
    std::vector<UniformBufferSlot> m_uniformSlots;

    UniformBufferSlot* GetUniformBufferSlot(ShaderType shaderType, size_t index)
    {
        index += UniformOffsetForShaderType(shaderType);

        for (UniformBufferSlot& slot : m_uniformSlots)
            if (slot.m_id == index)
                return &slot;

        return nullptr;
    }

    //
    struct StorageBufferSlot
    {
        uint32_t                            m_id;
        VulkanOptionalUpdatePerFrameBuffer  m_buffer;
    };
    std::vector<StorageBufferSlot> m_storageSlots;

    StorageBufferSlot* GetStorageBufferSlot(ShaderType shaderType, size_t index)
    {
        index += StorageOffsetForShaderType(shaderType);

        for (StorageBufferSlot& slot : m_storageSlots)
            if (slot.m_id == index)
                return &slot;

        return nullptr;
    }
};

