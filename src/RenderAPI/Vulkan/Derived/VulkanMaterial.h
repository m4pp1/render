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

    const size_t GetUniformBufferHandle(const ShaderType shaderType, const char* name) const            { return m_uniformSlots.GetSlotHandle(shaderType, name);        }
    void* MapUniformBuffer(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id)  { return m_uniformSlots.Map(logicalDevice, shaderType, id);     }
    void UnmapUniformBuffer(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id) { return m_uniformSlots.Unmap(logicalDevice, shaderType, id);   }

    const size_t GetStorageBufferHandle(const ShaderType shaderType, const char* name) const            { return m_storageSlots.GetSlotHandle(shaderType, name);        }
    void* MapStorageBuffer(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id)  { return m_storageSlots.Map(logicalDevice, shaderType, id);     }
    void UnmapStorageBuffer(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id) { return m_storageSlots.Unmap(logicalDevice, shaderType, id);   }

    void Bind();

private:
    struct TextureSlot
    {
        uint32_t        m_binding;
        TextureViewData m_viewData;
        bool            m_readOnly;
        VulkanTexture*  m_texture;
        TextureSampler* m_sampler;
    };
    std::vector<TextureSlot> m_textureSlots; // retained for cleanup
#if 1
    void WriteTexture(const TextureSlot& slot, DescriptorSetChain::ChainWrites& chainWrites);
#else
    void WriteTexture(const TextureSlot& slot, size_t swapIndex, DescriptorSetChain::DescriptorWrites& descriptorWrites);
#endif

    struct CustomSamplerSlot
    {
        uint32_t        m_binding;
        TextureSampler* m_sampler;
    };
    std::vector<CustomSamplerSlot> m_customSamplers;
#if 1
    void WriteCustomSampler(const CustomSamplerSlot& slot, DescriptorSetChain::ChainWrites& chainWrites);
#else
    void WriteCustomSampler(const CustomSamplerSlot& slot, size_t swapIndex, DescriptorSetChain::DescriptorWrites& descriptorWrites);
#endif

    void UploadIfDirty(LogicalDevice* logicalDevice, const int swapIndex);

    DescriptorSetChain m_descriptorSet;
    DescriptorPool* m_descriptorSetPool;

    //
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
            size_t                              m_binding;
            ShaderType                          m_shaderType;
            VulkanOptionalUpdatePerFrameBuffer  m_buffer;
        };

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
                if (slot.m_shaderType == shaderType && !strcmp(slot.m_name, name))
                    return slot.m_binding;

            assertm(false, "failed to find slot for ShaderType:%d name:%s", shaderType, name);
            return -1;
        }

        Slot* GetSlot(ShaderType shaderType, size_t index)
        {
            for (Slot& slot : m_slots)
                if (slot.m_binding == index)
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

    BufferSlotArray m_uniformSlots;
    BufferSlotArray m_storageSlots;
};

