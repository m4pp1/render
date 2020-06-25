// DescriptorSet: an instance of a DescriptorSetLayout, with actual bindings applied(eg.image pointers)

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#include "VulkanDebug.h"
#include "DescriptorSetLayout.h"
#include "DeferredDestroy.h" // bad. move code to cpp

struct DescriptorSetChain
{
    struct DescriptorWrites
    {
        DescriptorWrites()
            : m_descriptorSet(nullptr)
        {

        }

        DescriptorWrites(VkDescriptorSet descriptorSet)
            : m_descriptorSet(descriptorSet)
        {
        }

        ~DescriptorWrites()
        {
            for (std::vector<VkDescriptorBufferInfo*>::iterator iter = m_buffers.begin(); iter != m_buffers.end(); ++iter)
                delete *iter;

            for (std::vector<VkDescriptorImageInfo*>::iterator iter = m_images.begin(); iter != m_images.end(); ++iter)
                delete *iter;
        }

        VkDescriptorSet m_descriptorSet;
        std::vector<VkWriteDescriptorSet> m_writes;
        std::vector<VkDescriptorBufferInfo*> m_buffers;
        std::vector<VkDescriptorImageInfo*> m_images;

        // tbh: could pass the Buffer directly
        void SetUniformBuffer(int bindingIndex, VkBuffer vkBuffer, int offset, size_t size, bool dynamic)
        {
            SetGenericBuffer(bindingIndex, vkBuffer, offset, size, dynamic ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC : VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);
        }

        void SetStorageBuffer(int bindingIndex, VkBuffer vkBuffer, int offset, size_t size, bool dynamic)
        {
            SetGenericBuffer(bindingIndex, vkBuffer, offset, size, dynamic ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER);
        }

        // tbh: could pass the ImageView and ImageSampler
        void SetCombinedImageAndSampler(int bindingIndex, VkSampler vkSampler, VkImageView vkImageView, VkImageLayout layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
        {
            assert(m_descriptorSet);

            VkDescriptorImageInfo* imageInfo = new VkDescriptorImageInfo;
            imageInfo->imageLayout = layout;
            imageInfo->imageView = vkImageView;
            imageInfo->sampler = vkSampler;
            m_images.push_back(imageInfo);

            VkWriteDescriptorSet descriptorWrite = {};
            descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            descriptorWrite.dstSet = m_descriptorSet;
            descriptorWrite.dstBinding = bindingIndex; // binding index as it appears in the vertex shader "layout(binding = 0) uniform UniformBufferObject"
            descriptorWrite.dstArrayElement = 0; // it's a single element array (ie. not an array)
            descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            descriptorWrite.descriptorCount = 1; // can set >1
            descriptorWrite.pImageInfo = imageInfo;
            m_writes.push_back(descriptorWrite);
        }

        void SetSampler(int bindingIndex, VkSampler vkSampler)
        {
            VkDescriptorImageInfo* imageInfo = new VkDescriptorImageInfo;
            imageInfo->imageLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            imageInfo->imageView = nullptr;
            imageInfo->sampler = vkSampler;
            m_images.push_back(imageInfo);

            VkWriteDescriptorSet descriptorWrite = {};
            descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            descriptorWrite.dstSet = m_descriptorSet;
            descriptorWrite.dstBinding = bindingIndex;
            descriptorWrite.dstArrayElement = 0; // it's a single element array (ie. not an array)
            descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
            descriptorWrite.descriptorCount = 1; // can set >1
            descriptorWrite.pImageInfo = imageInfo;
            m_writes.push_back(descriptorWrite);
        }

    private:
        void SetGenericBuffer(int bindingIndex, VkBuffer vkBuffer, int offset, size_t size, VkDescriptorType vkDescriptorType)
        {
            assert(m_descriptorSet);

            VkDescriptorBufferInfo* bufferInfo = new VkDescriptorBufferInfo;
            bufferInfo->buffer = vkBuffer;
            bufferInfo->offset = offset;
            bufferInfo->range = size;
            m_buffers.push_back(bufferInfo);

            VkWriteDescriptorSet descriptorWrite = {};
            descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            descriptorWrite.dstSet = m_descriptorSet;
            descriptorWrite.dstBinding = bindingIndex; // binding index as it appears in the vertex shader "layout(binding = 0) uniform UniformBufferObject"
            descriptorWrite.dstArrayElement = 0; // it's a single element array (ie. not an array)
            descriptorWrite.descriptorType = vkDescriptorType;
            descriptorWrite.descriptorCount = 1; // can set >1
            descriptorWrite.pBufferInfo = bufferInfo;
            m_writes.push_back(descriptorWrite);
        }
    };

    struct DebugInfo
    {
        bool operator==(const DebugInfo& other)
        {
            return
                m_type == other.m_type &&
                m_binding == other.m_binding;
        }

        VkDescriptorType    m_type;
        int                 m_binding;
    };

    void Init(LogicalDevice* logicalDevice, VkDescriptorSetLayout vkDescriptorSetLayout, VkDescriptorPool vkDescriptorPool, uint32_t setID, size_t numSwapIndex, const char* name)
    {
        #ifdef VK_DESCRIPTOR_SET_DEBUG_INFO
        m_setID = setID;
        #endif

        std::vector<VkDescriptorSetLayout> layouts(numSwapIndex, vkDescriptorSetLayout); // funky, second param is thing to copy!

        VkDescriptorSetAllocateInfo allocInfo = {};
        allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        allocInfo.descriptorPool = vkDescriptorPool;
        allocInfo.descriptorSetCount = static_cast<uint32_t>(numSwapIndex);
        allocInfo.pSetLayouts = layouts.data();

        // allocate a descriptor set per swap chain index, directly into m_descriptorSets[]
        m_descriptorSets.resize(numSwapIndex);
        VkResult result = vkAllocateDescriptorSets(logicalDevice->GetDevice(), &allocInfo, m_descriptorSets.data());
        assert(result == VK_SUCCESS);

        // set debug name on each
        for (VkDescriptorSet vkDescriptorSet : m_descriptorSets)
            VulkanDebug::SetObjectName(VK_OBJECT_TYPE_DESCRIPTOR_SET, (uint64_t)vkDescriptorSet, name);
    }

    void Write(VkDevice vkLogicalDevice, const DescriptorWrites& descriptorWrites, const DescriptorSetLayout& validationLayout)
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

    void Done(LogicalDevice* logicalDevice, VkDescriptorPool vkDescriptorPool)
    {
#if 0
        VkResult result = vkFreeDescriptorSets(logicalDevice->GetDevice(), vkDescriptorPool, (uint32_t)m_descriptorSets.size(), m_descriptorSets.data());
        assert(result == VK_SUCCESS);
#else
        DeferredDestroy::Destroy(vkDescriptorPool, (uint32_t)m_descriptorSets.size(), m_descriptorSets.data());
        /*DeferredDestroy::Data destroyData;
        destroyData.type = DeferredDestroy::Data::ResourceType_DescriptorSet;
        destroyData.frameIndex = DeferredDestroy::m_frameIndex;

        DeferredDestroy::Data::DescriptorSetParams& params = destroyData.descriptorSetData;
        params.vkDescriptorPool = vkDescriptorPool;
        assert(m_descriptorSets.size() < ARRAY_SIZE(params.vkDescriptorSets));
        memcpy(params.vkDescriptorSets, m_descriptorSets.data(), m_descriptorSets.size() * sizeof(VkDescriptorSet));
        params.numDescriptorSets = (uint32_t)m_descriptorSets.size();
        DeferredDestroy::m_deferredDestroys.push_back(destroyData);*/
#endif
    }

    VkDescriptorSet Get(size_t swapIndex) const { return m_descriptorSets[swapIndex]; }

    std::vector<VkDescriptorSet> m_descriptorSets;
    #ifdef VK_DESCRIPTOR_SET_DEBUG_INFO
    uint32_t m_setID;
    std::vector<DebugInfo> m_debugInfo;
    #endif
};
