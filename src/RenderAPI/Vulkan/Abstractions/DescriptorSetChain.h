// DescriptorSet: an instance of a DescriptorSetLayout, with actual bindings applied(eg.image pointers)

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#include "VulkanDebug.h"
#include "DescriptorSetLayout.h"

struct Buffer;

struct DescriptorSetChain
{
    // use this structure to queue up writes [to a single descriptor set], then call Write()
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
        void SetCombinedImageAndSampler(int bindingIndex, VkSampler vkSampler, VkImageView vkImageView, VkImageLayout vkImageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
        {
            assert(vkImageView);
            assert(vkSampler);
            SetGenericImageOrSampler(bindingIndex, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, vkImageView, vkSampler, vkImageLayout);
        }

        void SetSampledImage(int bindingIndex, VkImageView vkImageView, VkImageLayout vkImageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
        {
            assert(vkImageView);
            SetGenericImageOrSampler(bindingIndex, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, vkImageView, nullptr, vkImageLayout);
        }

        void SetSampler(int bindingIndex, VkSampler vkSampler)
        {
            assert(vkSampler);
            SetGenericImageOrSampler(bindingIndex, VK_DESCRIPTOR_TYPE_SAMPLER, nullptr, vkSampler, VK_IMAGE_LAYOUT_UNDEFINED);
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

        void SetGenericImageOrSampler(int bindingIndex, VkDescriptorType vkDescriptorType, VkImageView vkImageView, VkSampler vkSampler, VkImageLayout vkImageLayout)
        {
            assert(m_descriptorSet);

            VkDescriptorImageInfo* imageInfo = new VkDescriptorImageInfo;
            imageInfo->imageView = vkImageView;
            imageInfo->sampler = vkSampler;
            imageInfo->imageLayout = vkImageLayout;
            m_images.push_back(imageInfo);

            VkWriteDescriptorSet descriptorWrite = {};
            descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            descriptorWrite.dstSet = m_descriptorSet;
            descriptorWrite.dstBinding = bindingIndex; // binding index as it appears in the vertex shader "layout(binding = 0) uniform UniformBufferObject"
            descriptorWrite.dstArrayElement = 0; // it's a single element array (ie. not an array)
            descriptorWrite.descriptorType = vkDescriptorType;
            descriptorWrite.descriptorCount = 1; // can set >1
            descriptorWrite.pImageInfo = imageInfo;
            m_writes.push_back(descriptorWrite);
        }
    };

    enum BufferType
    {
        BufferType_Uniform,
        BufferType_Storage,
    };

    // use this structure to queue up writes to a full swapchain
    // probably interface should be roughly consistent with DescriptorWrites
    // the intent is to move any swapIndex iteration from the caller into this code
    // in some cases the caller will need to build vector<>s of either vulkan types or structs declared here
    // but ultimately we pass the data we are supplied on to a DescriptorWrites method
    struct ChainWrites
    {
        ChainWrites(DescriptorSetChain& chain)
            : m_chain(chain)
            , m_chainSize(m_chain.m_descriptorSets.size())
        {
            m_writes.resize(m_chainSize);
            for (int i = 0; i < m_chainSize; ++i)
            {
                m_writes[i].m_descriptorSet = chain.m_descriptorSets[i];
            }
        }

        void SetCombinedImageSampler(int binding, VkSampler vkSampler, std::vector<VkImageView>& vkImageViews, VkImageLayout layout)
        {
            for (int i = 0; i < m_chainSize; ++i)
            {
                m_writes[i].SetCombinedImageAndSampler(binding, vkSampler, vkImageViews[i], layout);
            }
        }

        void SetSampledImage(int binding, std::vector<VkImageView>& vkImageViews, VkImageLayout layout)
        {
            for (int i = 0; i < m_chainSize; ++i)
            {
                m_writes[i].SetSampledImage(binding, vkImageViews[i], layout);
            }
        }

        void SetSampler(int binding, VkSampler vkSampler)
        {
            for (int i = 0; i < m_chainSize; ++i)
            {
                m_writes[i].SetSampler(binding, vkSampler);
            }
        }

        // possibly we could move some of these parameters out of the struct and into the function params
        struct Buffer
        {
            VkBuffer vkBuffer;
            int offset;
            size_t size;
        };
        template<DescriptorSetChain::BufferType T>
        void SetBuffer(int binding, const std::vector<Buffer>& buffers, bool dynamic)
        {
            for (int i = 0; i < m_chainSize; ++i)
            {
                const Buffer& buffer = buffers[i];
                switch (T)
                {
                case BufferType_Uniform:
                    m_writes[i].SetUniformBuffer(binding, buffer.vkBuffer, buffer.offset, buffer.size, dynamic);
                    break;
                case BufferType_Storage:
                    m_writes[i].SetStorageBuffer(binding, buffer.vkBuffer, buffer.offset, buffer.size, dynamic);
                    break;
                }
            }
        }

        // DescriptorWrites doesn't have this method, as it's in DescriptorSetChain::Write() instead (could change, but it's caller code is shorter like this)
        void Write(VkDevice vkLogicalDevice, const DescriptorSetLayout& layout)
        {
            for (int i = 0; i < m_chainSize; ++i)
            {
                m_chain.Write(vkLogicalDevice, m_writes[i], layout);
            }
        }

        DescriptorSetChain& m_chain;
        size_t m_chainSize;
        std::vector<DescriptorWrites> m_writes;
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

    void Init(LogicalDevice* logicalDevice, VkDescriptorSetLayout vkDescriptorSetLayout, VkDescriptorPool vkDescriptorPool, uint32_t setID, size_t numSwapIndex, const char* name);
    void Write(VkDevice vkLogicalDevice, const DescriptorWrites& descriptorWrites, const DescriptorSetLayout& validationLayout);
    void Done(LogicalDevice* logicalDevice, VkDescriptorPool vkDescriptorPool);

    VkDescriptorSet Get(size_t swapIndex) const { return m_descriptorSets[swapIndex]; }

    std::vector<VkDescriptorSet> m_descriptorSets;
    #ifdef VK_DESCRIPTOR_SET_DEBUG_INFO
    uint32_t m_setID;
    std::vector<DebugInfo> m_debugInfo;
    #endif
};
