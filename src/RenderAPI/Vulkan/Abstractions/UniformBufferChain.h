// a multi-swapchain uniform specific buffer

#pragma once
#include "stdafx.h"
#include "Buffer.h"
#include "LogicalDevice.h"
#include "DescriptorSetChain.h"

// where possible favour TypedUniformBufferChain
// ugh: this is forcibly HOST_COHERENT (but still an improvement on block copying code), consider reworking to reuse a set of VulkanGenericBuffer
struct UniformBufferChain
{
    void Init(LogicalDevice* logicalDevice, size_t numSwapIndex, size_t bufferSize)
    {
        m_buffer.resize(numSwapIndex);
        for (size_t i = 0; i < numSwapIndex; i++)
        {
            m_buffer[i].InitBase(
                logicalDevice,
                bufferSize,
                VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        }
    }

    void Done(LogicalDevice* logicalDevice)
    {
        for (std::vector<Buffer>::iterator iter = m_buffer.begin(); iter != m_buffer.end(); ++iter)
        {
            iter->Done(logicalDevice);
        }
    }

    void AddDescriptorWrite(DescriptorSetChain::DescriptorWrites& descriptorWrites, int bindingIndex, size_t swapIndex)
    {
        descriptorWrites.SetUniformBuffer(bindingIndex, m_buffer[swapIndex].vkBuffer, 0, m_buffer[swapIndex].m_size);
    }

    void UpdateRaw(LogicalDevice* logicalDevice, const void* newData, size_t swapIndex)
    {
        VkDevice vkLogicalDevice = logicalDevice->GetDevice();
        Buffer& uniformBuffer = m_buffer[swapIndex];
        size_t bufferSize = uniformBuffer.m_size;

        void* data = uniformBuffer.Map(vkLogicalDevice, 0, bufferSize);
        memcpy(data, newData, bufferSize);
        uniformBuffer.Unmap(vkLogicalDevice);
    }

    std::vector<Buffer>     m_buffer;
};

template<typename T>
struct TypedUniformBufferChain : public UniformBufferChain
{
    void Init(LogicalDevice* logicalDevice, size_t numSwapIndex)
    {
        UniformBufferChain::Init(logicalDevice, numSwapIndex, sizeof(T));
    }

    void Update(LogicalDevice* logicalDevice, const T& newData, size_t swapIndex)
    {
        UniformBufferChain::UpdateRaw(logicalDevice, &newData, swapIndex);
    }
};