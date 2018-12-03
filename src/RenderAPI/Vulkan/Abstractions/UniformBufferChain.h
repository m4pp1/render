// a multi-swapchain uniform specific buffer

#pragma once
#include "stdafx.h"
#include "Buffer.h"
#include "LogicalDevice.h"
#include "DescriptorSetChain.h"

// where possible favour TypedUniformBufferChain
// TODO: merge with VulkanGenericBuffer
struct UniformBufferChain
{
    void Init(LogicalDevice* logicalDevice, size_t numSwapIndex, size_t bufferSize, bool dynamic, const char* debugName)
    {
        m_dynamic = dynamic;

        m_stagingBuffer.InitBase(logicalDevice, bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        
        m_buffer.resize(numSwapIndex);
        for (size_t i = 0; i < numSwapIndex; i++)
        {
            m_buffer[i].InitBase(
                logicalDevice,
                bufferSize,
                VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        }

        if (debugName)
        {
            char name[256];
            sprintf_s(name, "%s-staging", debugName);
            logicalDevice->SetObjectName(VK_DEBUG_REPORT_OBJECT_TYPE_BUFFER_EXT, (uint64_t)m_stagingBuffer.vkBuffer, debugName);

            for (size_t i = 0; i < numSwapIndex; i++)
            {
                sprintf_s(name, "%s-swapIndex%d", debugName, (int)i);
                logicalDevice->SetObjectName(VK_DEBUG_REPORT_OBJECT_TYPE_BUFFER_EXT, (uint64_t)m_buffer[i].vkBuffer, name);
            }
        }
    }

    void Done(LogicalDevice* logicalDevice)
    {
        for (std::vector<Buffer>::iterator iter = m_buffer.begin(); iter != m_buffer.end(); ++iter)
        {
            iter->Done(logicalDevice);
        }

        m_stagingBuffer.Done(logicalDevice);
    }

    void AddDescriptorWrite(DescriptorSetChain::DescriptorWrites& descriptorWrites, int bindingIndex, size_t swapIndex)
    {
        descriptorWrites.SetUniformBuffer(bindingIndex, m_buffer[swapIndex].vkBuffer, 0, m_buffer[swapIndex].m_size, m_dynamic);
    }

    void* MapStagingBuffer(LogicalDevice* logicalDevice)
    {
        return m_stagingBuffer.Map(logicalDevice->GetDevice(), 0, m_stagingBuffer.m_size);
    }

    void UnmapStagingBuffer(LogicalDevice* logicalDevice)
    {
        m_stagingBuffer.Unmap(logicalDevice->GetDevice());
    }

    void CopyStagingToLive(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, size_t swapIndex, bool wait)
    {
        if (wait)
            m_stagingBuffer.CopyAndWait(commandBuffer, logicalDevice, m_stagingBuffer, m_buffer[swapIndex], m_stagingBuffer.m_size);
        else
            m_stagingBuffer.CopyNoWait(commandBuffer, logicalDevice, m_stagingBuffer, m_buffer[swapIndex], m_stagingBuffer.m_size);
    }

    void UpdateRaw(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, const void* newData, size_t swapIndex)
    {
        void* data = MapStagingBuffer(logicalDevice);
        memcpy(data, newData, m_stagingBuffer.m_size);
        UnmapStagingBuffer(logicalDevice);
        CopyStagingToLive(logicalDevice, commandBuffer, swapIndex, true);
    }

    bool                    m_dynamic;
    std::vector<Buffer>     m_buffer;
    Buffer                  m_stagingBuffer;
};

template<typename T, const int Max>
struct TypedUniformBufferChain : public UniformBufferChain
{
    void Init(LogicalDevice* logicalDevice, size_t numSwapIndex, bool dynamic, const char* debugName)
    {
        UniformBufferChain::Init(logicalDevice, numSwapIndex, sizeof(T) * Max, dynamic, debugName);
    }

    void BeginFrame()
    {
        m_currIndex = 0;
    }

    size_t Update(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, const T& newData)
    {
        assert(m_currIndex < Max);
        memcpy(&m_cpuBuffer[m_currIndex], &newData, sizeof(T));

        return m_currIndex++;
    }

    void EndFrame(VkCommandBuffer vkCommandBuffer, size_t swapIndex)
    {
        m_buffer[swapIndex].Update(vkCommandBuffer, &m_cpuBuffer[0]);
    }

    T   m_cpuBuffer[Max];
    int m_currIndex;
};