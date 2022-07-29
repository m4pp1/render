#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanBuffer.h"
#include "RenderAPI/Vulkan/Util/DescriptorPoolManager/Manager.h"

VulkanStructuredBuffer::VulkanStructuredBuffer(
    LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const ResourceName& debugName,
    const Vulkan::DescriptorSets set, const uint32_t binding,
    const void* data, const uint structSize, const uint num, const bool isDynamic)
    : VulkanGenericBuffer(logicalDevice, tempCommandBuffer, debugName, data, structSize, num, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, isDynamic)
    , m_descriptorSetID(set)
    , m_bindName(debugName)
{
    if (m_descriptorSetID != Vulkan::num_DescriptorSet)
    {
        const size_t numSwapIndex = gVulkan.m_swapChain.GetNum();
        VkDevice vkLogicalDevice = logicalDevice->GetDevice();
        const char* debugName = m_bindName.NameOrNull() ? m_bindName.NameOrNull() : "StructuredBuffer";

        gVulkan.m_descriptorPoolManager->InitDescriptorSetChainFromGlobalPool(m_descriptorSet, set, debugName, PoolTracking);

        DescriptorSetChain::ChainWrites chainWrites(m_descriptorSet);
        m_dynamicBuffer.ChainWriteStorageBuffer(chainWrites, binding);
        chainWrites.Write(vkLogicalDevice, *gVulkan.m_descriptorSetLayout[set]);
    }
}

VulkanStructuredBuffer::~VulkanStructuredBuffer()
{
    if (m_descriptorSetID != Vulkan::num_DescriptorSet)
        //m_descriptorSet.Done(&gVulkan.m_logicalDevice, gVulkan.m_descriptorPool[m_descriptorSetID]->Get());
        gVulkan.m_descriptorPoolManager->DoneDesciptorSetChain(m_descriptorSet, gVulkan.m_descriptorPool[m_descriptorSetID], PoolTracking);
}

void VulkanStructuredBuffer::Bind(const uint32_t swapIndex)
{
    Get(swapIndex); // feels wrong, but something has to upload the buffer

    if (m_descriptorSetID != Vulkan::num_DescriptorSet)
    {
        // descriptorSets[]
        const size_t numChains = 1;
        const DescriptorSetChain* chains[1];
        chains[0] = &m_descriptorSet;

        // dynamicOffsets[]
        //std::vector<uint32_t> dynamicOffsets;

        // bind
        gVulkan.CMD_BindDescriptorSetsToCurrentPipeline(m_bindName.NameOrNull(), m_descriptorSetID, chains, numChains, nullptr, 0);
    }
}
