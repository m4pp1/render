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
class VulkanPipelineState;

class VulkanMaterial : public Material
{
public:
    VulkanMaterial(VulkanPipelineState* pipeline, const MaterialSetup& materialSetup/*, const MaterialSlots& materialSlots*/);
    ~VulkanMaterial();

    const DescriptorSetChain& Get() const { return m_descriptorSet; }

    const size_t GetUniformBufferHandle(const ShaderType shaderType, const char* name) const;
    void* MapUniformBuffer(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id);
    void UnmapUniformBuffer(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id);

    const size_t GetStorageBufferHandle(const ShaderType shaderType, const char* name) const;
    void* MapStorageBuffer(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id);
    void UnmapStorageBuffer(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id);

    void Bind();

private:
    struct TextureSlot
    {
        uint32_t        m_binding;
        bool            m_readOnly;
        Texture*        m_texture;
        TextureSampler* m_sampler;
    };
    std::vector<TextureSlot> m_textureSlots; // retained for cleanup
    void WriteTexture(const TextureSlot& slot, size_t swapIndex, DescriptorSetChain::DescriptorWrites& descriptorWrites);

    void UploadIfDirty(LogicalDevice* logicalDevice, const int swapIndex);

    DescriptorSetChain m_descriptorSet;

    //
    template<uint32_t VertOffset, uint32_t FragOffset>
    struct BufferSlotArray
    {
        ~BufferSlotArray()
        {
            for (Slot& slot : m_slots)
            {
                slot.m_buffer.Done(&gVulkan.m_logicalDevice);
            }
        }

        struct Slot
        {
            const char*                         m_name;
            size_t                              m_id;
            ShaderType                          m_shaderType;
            VulkanOptionalUpdatePerFrameBuffer  m_buffer;
        };

        static const int GetOffsetForShaderType(ShaderType shaderType)
        {
            switch (shaderType)
            {
            case ShaderType_Vert:
                return VertOffset;
            case ShaderType_Frag:
                return FragOffset;
            default:
                assert(false);
            }
            return 0;
        }

        void* Map(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id)
        {
            Slot* slot = GetSlot(shaderType, id);
            assert(slot);

            return slot->m_buffer.Map();
        }

        void Unmap(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id)
        {
            Slot* slot = GetSlot(shaderType, id);
            assert(slot);

            slot->m_buffer.Unmap();
        }

        // TODO: this should return an actual handle (array index), not just the id :P
        size_t GetSlotHandle(const ShaderType shaderType, const char* name) const
        {
            for (const Slot& slot : m_slots)
                if (slot.m_shaderType == shaderType && slot.m_name == name)
                    return slot.m_id;

            assert(false);
            return -1;
        }

        Slot* GetSlot(ShaderType shaderType, size_t index)
        {
            index += GetOffsetForShaderType(shaderType);

            for (Slot& slot : m_slots)
                if (slot.m_id == index)
                    return &slot;

            return nullptr;
        }

        void UploadIfDirty(const size_t swapIndex)
        {
            bool anyDirty = false;

            for (Slot& slot : m_slots)
                if (slot.m_buffer.IsDirty(swapIndex))
                    anyDirty = true;

            if (anyDirty)
            {
                for (Slot& slot : m_slots)
                {
                    if (slot.m_buffer.IsDirty(swapIndex))
                        slot.m_buffer.Upload(gVulkan.m_perFrameBuffer, swapIndex);
                }
            }
        }

        std::vector<Slot> m_slots;
    };

    typedef BufferSlotArray</*Vulkan::MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer, Vulkan::MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer*/0,0> UniformBufferSlotArray;
    typedef BufferSlotArray</*Vulkan::MaterialDescriptorSetBinding_FirstVertMaterialStorageBuffer, Vulkan::MaterialDescriptorSetBinding_FirstFragMaterialStorageBuffer*/0,0> StorageBufferSlotArray;

    UniformBufferSlotArray m_uniformSlots;
    StorageBufferSlotArray m_storageSlots;
};

