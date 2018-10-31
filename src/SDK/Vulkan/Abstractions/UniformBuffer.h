// a multi-swapchain uniform specific buffer

#pragma once
#include "stdafx.h"
#include "Buffer.h"
#include "DescriptorSet.h"

template<typename T>
struct UniformBuffer
{
    void Init(LogicalDevice* logicalDevice, size_t numSwapIndex)
    {
        VkDeviceSize bufferSize = sizeof(T);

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

    void AddDescriptorWrite(DescriptorSet::DescriptorWrites& descriptorWrites, int bindingIndex, size_t swapIndex)
    {
        descriptorWrites.SetUniformBuffer(bindingIndex, m_buffer[swapIndex].vkBuffer, 0, sizeof(T));
    }

    void Update(LogicalDevice* logicalDevice, const T& newData, size_t swapIndex)
    {
        VkDevice vkLogicalDevice = logicalDevice->GetDevice();
        Buffer& uniformBuffer = m_buffer[swapIndex];

        void* data = uniformBuffer.Map(vkLogicalDevice, 0, sizeof(T));
        memcpy(data, &newData, sizeof(T));
        uniformBuffer.Unmap(vkLogicalDevice);
    }

    std::vector<Buffer>      m_buffer;
};