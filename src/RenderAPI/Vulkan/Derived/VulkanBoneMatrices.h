#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Util/VulkanOptionalUpdatePerFrameBuffer.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/Base/Buffer/BoneMatrices.h"

// heavily based on VulkanMaterial::UniformBufferSlot. can we share?
class VulkanBoneMatrices : public BoneMatrices
{
public:
    VulkanBoneMatrices(const ResourceName& debugName, const size_t num)
    {
        LogicalDevice& logicalDevice = gVulkan.m_logicalDevice;
        VkDevice vkLogicalDevice = gVulkan.GetVkDevice();
        size_t numSwapIndex = gVulkan.m_swapChain.GetNum();

        m_descriptorSet.Init(vkLogicalDevice, gVulkan.m_descriptorSetLayout[Vulkan::DescriptorSet_Skinning].Get(), gVulkan.m_descriptorPool[Vulkan::DescriptorSet_Skinning].Get(), Vulkan::DescriptorSet_Skinning, numSwapIndex);

        #ifdef DEBUG_USE_OBJECT_NAMES
        for (VkDescriptorSet vkDescriptorSet : m_descriptorSet.m_descriptorSets)
        {
            char name[256];
            sprintf_s(name, "%s-bm-ds-%llx", debugName.m_text.c_str(), (uint64_t)vkDescriptorSet);
            gVulkan.SetObjectName(VK_DEBUG_REPORT_OBJECT_TYPE_DESCRIPTOR_SET_EXT, (uint64_t)vkDescriptorSet, name);
        }
        #endif

        char name[256];
        sprintf_s(name, "%s-chain", debugName.m_text.c_str());
        m_buffer.Init(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, nullptr, sizeof(DirectX::XMMATRIX) * num, name);

        for (size_t swapIndex = 0; swapIndex < numSwapIndex; ++swapIndex)
        {
            DescriptorSetChain::DescriptorWrites descriptorWrites(m_descriptorSet.Get(swapIndex));
            m_buffer.WriteDescriptor(descriptorWrites, Vulkan::SkinningDescriptorSetBindings_BoneMatrices, swapIndex);
            m_descriptorSet.Write(vkLogicalDevice, descriptorWrites, gVulkan.m_descriptorSetLayout[Vulkan::DescriptorSet_Skinning]);
        }
    }

    ~VulkanBoneMatrices()
    {
        m_buffer.Done(&gVulkan.m_logicalDevice);
    }

    DirectX::XMMATRIX* Map()
    {
        return (DirectX::XMMATRIX*)m_buffer.Map();
    }

    void Unmap()
    {
        m_buffer.Unmap();
    }

    void Bind()
    {
        if (GetAsyncKeyState('X') == 0)
            UploadIfDirty(&gVulkan.m_logicalDevice, gVulkan.m_acquiredImageIndex);

        // descriptorSets[]
        const size_t numChains = 1;
        const DescriptorSetChain* chains[1];
        chains[0] = &m_descriptorSet;

        // dynamicOffsets[]
        std::vector<uint32_t> dynamicOffsets;

        // bind
        gVulkan.CMD_BindDescriptorSetsToCurrentPipeline("bones", Vulkan::DescriptorSet_Skinning, chains, numChains, dynamicOffsets);
    }

    void UploadIfDirty(LogicalDevice* logicalDevice, const int swapIndex)
    {
        if (m_buffer.IsDirty(swapIndex))
            m_buffer.Upload(gVulkan.m_perFrameBuffer, swapIndex);
    }

    const DescriptorSetChain& GetDescriptorSetChain() const
    {
        return m_descriptorSet;
    }

private:
    DescriptorSetChain                  m_descriptorSet;
    VulkanOptionalUpdatePerFrameBuffer  m_buffer;
};
