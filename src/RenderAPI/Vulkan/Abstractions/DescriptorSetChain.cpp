#include "stdafx.h"
#include "DescriptorSetChain.h"
#include "DeferredDestroy.h"

//#define DEBUG_INDIVIDUALLY_ALLOCATE_DESCRIPTOR_SETS

void DescriptorSetChain::Init(LogicalDevice* logicalDevice, VkDescriptorSetLayout vkDescriptorSetLayout, VkDescriptorPool vkDescriptorPool, uint32_t setID, size_t numSwapIndex, const char* name)
{
#ifdef VK_DESCRIPTOR_SET_DEBUG_INFO
    m_setID = setID;
#endif

    std::vector<VkDescriptorSetLayout> layouts(numSwapIndex, vkDescriptorSetLayout); // funky, second param is thing to copy!

    VkDescriptorSetAllocateInfo allocInfo = {};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = vkDescriptorPool;
#ifdef DEBUG_INDIVIDUALLY_ALLOCATE_DESCRIPTOR_SETS
    allocInfo.descriptorSetCount = 1;
    allocInfo.pSetLayouts = layouts.data();

    m_descriptorSets.resize(numSwapIndex);
    for(int i = 0; i < numSwapIndex; ++i)
    {
        VkResult result = vkAllocateDescriptorSets(logicalDevice->GetDevice(), &allocInfo, m_descriptorSets.data() + i);
        assert(result == VK_SUCCESS);
    }
#else
    allocInfo.descriptorSetCount = static_cast<uint32_t>(numSwapIndex);
    allocInfo.pSetLayouts = layouts.data();

    // allocate a descriptor set per swap chain index, directly into m_descriptorSets[]
    m_descriptorSets.resize(numSwapIndex);
    VkResult result = vkAllocateDescriptorSets(logicalDevice->GetDevice(), &allocInfo, m_descriptorSets.data());
    assert(result == VK_SUCCESS);
#endif

    // set debug name on each
    for (VkDescriptorSet vkDescriptorSet : m_descriptorSets)
        VulkanDebug::SetObjectName(VK_OBJECT_TYPE_DESCRIPTOR_SET, (uint64_t)vkDescriptorSet, name);
}

void DescriptorSetChain::Write(VkDevice vkLogicalDevice, const DescriptorWrites& descriptorWrites, const DescriptorSetLayout& validationLayout)
{
#ifdef VK_DESCRIPTOR_SET_DEBUG_INFO
    const DescriptorSetLayout::Bindings& layoutBindings = validationLayout.m_bindings;
    for (const VkWriteDescriptorSet& write : descriptorWrites.m_writes)
    {
        DebugInfo info;
        info.m_type = write.descriptorType;
        info.m_binding = write.dstBinding;

        // validate against layout bindings (since we can be a subset of layout, only requirement is that a matching version exists in the layout)
        bool found;
        for (const VkDescriptorSetLayoutBinding& layoutBinding : layoutBindings.m_bindings)
        {
            if (layoutBinding.binding == write.dstBinding)
            {
                assert(layoutBinding.descriptorType == write.descriptorType);
                assert(layoutBinding.descriptorCount == write.descriptorCount);
                found = true;
            }
        }
        assert(found);

        // add to debug info
        std::vector<DebugInfo>::const_iterator iter = std::find(m_debugInfo.begin(), m_debugInfo.end(), info);
        if (iter == m_debugInfo.end())
            m_debugInfo.push_back(info);
    }
#endif

    vkUpdateDescriptorSets(
        vkLogicalDevice,
        (uint32_t)descriptorWrites.m_writes.size(),
        descriptorWrites.m_writes.data(), // will also accept VkCopyDescriptorSet, to copy descriptors
        0,
        nullptr);
}

void DescriptorSetChain::Done(LogicalDevice* logicalDevice, VkDescriptorPool vkDescriptorPool)
{
#if 0 // free the descriptor set immediately (safe if it is only done during shutdown)
    VkResult result = vkFreeDescriptorSets(logicalDevice->GetDevice(), vkDescriptorPool, (uint32_t)m_descriptorSets.size(), m_descriptorSets.data());
    assert(result == VK_SUCCESS);
#else // safe if done at runtime
    DeferredDestroy::Destroy(vkDescriptorPool, (uint32_t)m_descriptorSets.size(), m_descriptorSets.data());
#endif
}
