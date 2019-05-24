#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Abstractions/UniformBufferChain.h"
#include "RenderAPI/Vulkan/Util/VulkanBindValidator.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/Base/Buffer/BoneMatrices.h"

// heavily based on VulkanMaterial::UniformBufferSlot. can we share?
class VulkanBoneMatrices : public BoneMatrices
{
public:
    VulkanBoneMatrices(const ResourceName& debugName, const size_t num)
        : m_hostCurrData(new DirectX::XMMATRIX[num])
        , m_hostDataSize(sizeof(DirectX::XMMATRIX)* num)
    {
        LogicalDevice& logicalDevice = gVulkan.m_logicalDevice;
        VkDevice vkLogicalDevice = gVulkan.GetVkDevice();
        size_t numSwapIndex = gVulkan.m_swapChain.GetNum();

        m_descriptorSet.Init(vkLogicalDevice, gVulkan.m_descriptorSetLayout[Vulkan::DescriptorSet_Skinning].Get(), gVulkan.m_descriptorPool[Vulkan::DescriptorSet_Skinning].Get(), Vulkan::DescriptorSet_Skinning, numSwapIndex);

        #ifdef DEBUG_USE_OBJECT_NAMES
        for (VkDescriptorSet vkDescriptorSet : m_descriptorSet.m_descriptorSets)
        {
            char name[256];
            sprintf_s(name, "%s-bm-ds", debugName.m_text.c_str());
            gVulkan.SetObjectName(VK_DEBUG_REPORT_OBJECT_TYPE_DESCRIPTOR_SET_EXT, (uint64_t)vkDescriptorSet, name);
        }
        #endif

        m_dirty.resize(numSwapIndex);

        char name[256];
        sprintf_s(name, "%s-chain", debugName.m_text.c_str());
        m_chain.Init(&logicalDevice, numSwapIndex, 1, m_hostDataSize, false, name);

        for (auto& dirty : m_dirty)
            dirty = true;
    }

    ~VulkanBoneMatrices()
    {
        m_chain.Done(&gVulkan.m_logicalDevice);
    }

    DirectX::XMMATRIX* Map()
    {
        return m_hostCurrData;
    }

    void Unmap()
    {
        for (auto& dirty : m_dirty)
            dirty = true;
    }

    void Bind()
    {
        int swapIndex = gVulkan.m_acquiredImageIndex;

        UploadIfDirty(&gVulkan.m_logicalDevice, swapIndex, gVulkan.m_copyCommandBuffer);

        // descriptorSets[]
        const size_t numChains = 1;
        const DescriptorSetChain* chains[1];
        chains[0] = &m_descriptorSet;

        #ifdef VK_VALIDATE_BINDINGS
        BindValidator validator(gVulkan.m_currPipeline);
        validator.ValidateDescriptorSets("bones", chains, numChains);
        #endif

        VkDescriptorSet descriptorSets[numChains];
        for (int i = 0; i < numChains; ++i)
            descriptorSets[i] = chains[i]->m_descriptorSets[swapIndex];

        // dynamicOffsets[]
        std::vector<uint32_t> dynamicOffsets;

        // bind
        gVulkan.m_currCommandBuffer->BindDescriptorSets(
            gVulkan.m_globalPipelineLayout.Get(),   // descriptor sets can be used with any pipeline with a compatible layout
            Vulkan::DescriptorSet_Skinning,         // first set index
            numChains,
            descriptorSets,
            dynamicOffsets);
    }

    void UploadIfDirty(LogicalDevice* logicalDevice, const int swapIndex, CommandBuffer* commandBuffer)
    {
        if (m_dirty[swapIndex])
        {
            DescriptorSetChain::DescriptorWrites descriptorWrites(m_descriptorSet.Get(swapIndex));
            UniformBufferChain& chain = m_chain;

            void* dstBytes = m_chain.MapStagingBuffer(logicalDevice, swapIndex);
            memcpy(dstBytes, m_hostCurrData, m_hostDataSize);
            m_chain.UnmapStagingBufferAndCopy(logicalDevice, swapIndex, commandBuffer, false);

            chain.AddDescriptorWrite(descriptorWrites, Vulkan::SkinningDescriptorSetBindings_BoneMatrices, swapIndex);

            m_descriptorSet.Write(logicalDevice->GetDevice(), descriptorWrites);

            m_dirty[swapIndex] = false;
        }
    }

    const DescriptorSetChain& GetDescriptorSetChain() const
    {
        return m_descriptorSet;
    }

private:
    DescriptorSetChain      m_descriptorSet;
    DirectX::XMMATRIX*      m_hostCurrData;
    size_t                  m_hostDataSize;
    UniformBufferChain      m_chain;
    std::vector<bool>       m_dirty;
};
