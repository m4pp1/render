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
    void Init(LogicalDevice* logicalDevice, size_t numSwapIndex, size_t numSlotsPerBuffer, size_t bufferSize, bool dynamic, const char* debugName)
    {
        m_dynamic = dynamic;
        m_numSlotsPerBuffer = numSlotsPerBuffer;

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
            logicalDevice->SetObjectName(VK_DEBUG_REPORT_OBJECT_TYPE_BUFFER_EXT, (uint64_t)m_stagingBuffer.m_vkBuffer, debugName);

            for (size_t i = 0; i < numSwapIndex; i++)
            {
                sprintf_s(name, "%s-swapIndex%d", debugName, (int)i);
                logicalDevice->SetObjectName(VK_DEBUG_REPORT_OBJECT_TYPE_BUFFER_EXT, (uint64_t)m_buffer[i].m_vkBuffer, name);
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
        descriptorWrites.SetUniformBuffer(bindingIndex, m_buffer[swapIndex].m_vkBuffer, 0, m_buffer[swapIndex].m_size / m_numSlotsPerBuffer, m_dynamic);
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
    size_t                  m_numSlotsPerBuffer;
    std::vector<Buffer>     m_buffer;
    Buffer                  m_stagingBuffer;
};

template<typename T, const int Max>
struct TypedUniformBufferChain : public UniformBufferChain
{
    void Init(LogicalDevice* logicalDevice, size_t numSwapIndex, bool dynamic, const char* debugName)
    {
        size_t uniformBufferAlignment = logicalDevice->GetUniformBufferAlignment();
        if (uniformBufferAlignment) // apparently alignment restriction is optional
            m_paddedSingleBufferSize = ((sizeof(T) + uniformBufferAlignment - 1) / uniformBufferAlignment) * uniformBufferAlignment;
        else
            m_paddedSingleBufferSize = sizeof(T);

        size_t allocSize = m_paddedSingleBufferSize * Max;
        m_allBuffers = new char[allocSize];

        UniformBufferChain::Init(logicalDevice, numSwapIndex, Max, allocSize, dynamic, debugName);
    }

    void Done(LogicalDevice* logicalDevice)
    {
        delete[] m_allBuffers;
        m_allBuffers = nullptr;
        
        UniformBufferChain::Done(logicalDevice);
    }

    void BeginFrame()
    {
        m_currIndex = -1; // start at invalid index. you must Update() first
    }

    void Update(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, const T& newData)
    {
        m_currIndex++;
        assert(m_currIndex < Max);

        char* dst = &m_allBuffers[m_currIndex * m_paddedSingleBufferSize];
        memcpy(dst, &newData, sizeof(T));
    }

    size_t GetOffset() const
    {
        assertm(m_currIndex >= 0, "you must Update() to write data before you attempt to reference it");
        return m_currIndex * m_paddedSingleBufferSize;
    }

    void EndFrame(VkCommandBuffer vkCommandBuffer, size_t swapIndex)
    {
        m_buffer[swapIndex].Update(vkCommandBuffer, m_allBuffers);
    }

    // fixed data
    size_t  m_paddedSingleBufferSize;
    char*   m_allBuffers;

    // variable data
    int     m_currIndex;
};