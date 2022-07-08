// DescriptorPool: how many of each type of type we need for a pool
// needed to create DescriptorSet

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#include "DescriptorSetLayout.h"

struct DescriptorPool
{
    struct PoolSizes
    {
        std::vector<VkDescriptorPoolSize> m_poolSizes;
        // removing all this so it's now pretty damned similar to a descriptor set layout. merge?
        //size_t m_chainSize;
        //size_t m_maxSets;
        //
        //PoolSizes(const size_t chainSize, const size_t maxSets)
        //    : m_chainSize(chainSize)
        //    , m_maxSets(maxSets)
        //{
        //}

        void AddUniformBuffers(size_t numPerItem, const bool dynamic)
        {
            assert(numPerItem > 0);
            AddGenericBuffers(numPerItem, dynamic ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC : VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);
        }
        void AddStorageBuffers(size_t numPerItem, const bool dynamic)
        {
            assert(numPerItem > 0);
            AddGenericBuffers(numPerItem, dynamic ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER);
        }
        void AddCombinedImageSamplerLayouts(size_t numPerItem)
        {
            assert(numPerItem > 0);

            VkDescriptorPoolSize poolSize;
            poolSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            poolSize.descriptorCount = static_cast<uint32_t>(numPerItem/* * m_maxSets * m_chainSize*/);
            m_poolSizes.push_back(poolSize);
        }
        void AddSamplers(size_t numPerItem)
        {
            assert(numPerItem > 0);

            VkDescriptorPoolSize poolSize;
            poolSize.type = VK_DESCRIPTOR_TYPE_SAMPLER;
            poolSize.descriptorCount = static_cast<uint32_t>(numPerItem/* * m_maxSets * m_chainSize*/);
            m_poolSizes.push_back(poolSize);
        }
    private:
        void AddGenericBuffers(size_t numPerItem, VkDescriptorType vkDescriptorType)
        {
            VkDescriptorPoolSize poolSize;
            poolSize.type = vkDescriptorType;
            poolSize.descriptorCount = static_cast<uint32_t>(numPerItem/* * m_maxSets * m_chainSize*/);
            m_poolSizes.push_back(poolSize);
        }
    };

    void Init(VkDevice vkLogicalDevice, const PoolSizes& poolSizes, const int maxSets, const int chainSize, const DescriptorSetLayout& validationLayout)
    {
        #ifdef VK_DESCRIPTOR_SET_DEBUG_INFO
#if 0
        // >> awful fudge for VulkanSDK removal, change to vulkan_core.h
        const int VK_DESCRIPTOR_TYPE_BEGIN_RANGE = VK_DESCRIPTOR_TYPE_SAMPLER;
        const int VK_DESCRIPTOR_TYPE_END_RANGE = VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT;
        const int VK_DESCRIPTOR_TYPE_RANGE_SIZE = (VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT - VK_DESCRIPTOR_TYPE_SAMPLER + 1);
        // <<
#endif

        int layoutTypeCount[VK_DESCRIPTOR_TYPE_RANGE_SIZE] = { 0 };
        for (const VkDescriptorSetLayoutBinding& layoutBinding : validationLayout.m_bindings.m_bindings)
            layoutTypeCount[layoutBinding.descriptorType] += layoutBinding.descriptorCount * (uint32_t)maxSets * (uint32_t)chainSize;

        int poolTypeCount[VK_DESCRIPTOR_TYPE_RANGE_SIZE] = { 0 };
        for (const VkDescriptorPoolSize& poolSize : poolSizes.m_poolSizes)
            poolTypeCount[poolSize.type] += poolSize.descriptorCount * (uint32_t)maxSets * (uint32_t)chainSize;

        for (uint32_t i = 0; i < VK_DESCRIPTOR_TYPE_RANGE_SIZE; ++i)
        {
            VkDescriptorType type = (VkDescriptorType)i;
            assert(layoutTypeCount[type] == poolTypeCount[type]);
        }
        #endif

        VkDescriptorPoolCreateInfo poolInfo = {}; // note: to be able to free individual descriptor sets, set VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT in flags
        poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        poolInfo.poolSizeCount = (uint32_t)poolSizes.m_poolSizes.size();
        poolInfo.pPoolSizes = poolSizes.m_poolSizes.data();
        poolInfo.maxSets = (uint32_t)maxSets * (uint32_t)chainSize;
        poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;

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
