// DescriptorPool: how many of each type of type we need for a pool
// needed to create DescriptorSet

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

struct DescriptorPool
{
    struct PoolSizes
    {
        std::vector<VkDescriptorPoolSize> m_poolSizes;
        size_t m_chainSize;

        PoolSizes(size_t chainSize)
            : m_chainSize(chainSize)
        {
        }

        void AddUniformBuffers(size_t count, const bool dynamic)
        {
            VkDescriptorPoolSize poolSize;
            poolSize.type = dynamic ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC : VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            poolSize.descriptorCount = static_cast<uint32_t>(m_chainSize * count); // tbh: not too sure about this
            m_poolSizes.push_back(poolSize);

        }
        void AddSamplerLayouts(size_t count)
        {
            VkDescriptorPoolSize poolSize;
            poolSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            poolSize.descriptorCount = static_cast<uint32_t>(m_chainSize * count);
            m_poolSizes.push_back(poolSize);
        }
    };

    void Init(VkDevice vkLogicalDevice, const PoolSizes& poolSizes, const size_t maxSets)
    {
        VkDescriptorPoolCreateInfo poolInfo = {};
        poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        poolInfo.poolSizeCount = (uint32_t)poolSizes.m_poolSizes.size();
        poolInfo.pPoolSizes = poolSizes.m_poolSizes.data();
        poolInfo.maxSets = (uint32_t)maxSets; // to be able to free individual descriptor sets, set VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT in flags

        VkResult result = vkCreateDescriptorPool(vkLogicalDevice, &poolInfo, nullptr, &m_vkDescriptorPool);
        assert(result == VK_SUCCESS);
    }

    void Done(VkDevice vkLogicalDevice)
    {
        vkDestroyDescriptorPool(vkLogicalDevice, m_vkDescriptorPool, nullptr);
    }

    VkDescriptorPool Get() const { return m_vkDescriptorPool; }

    VkDescriptorPool m_vkDescriptorPool;
};
