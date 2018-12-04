// a multi-swapchain uniform specific buffer.
// we want
// - per-frame data
// - data to be uploaded without an explicit sync 
//   which is only possible otherwise with vkCmdUpdateBuffer(),
//   which writes data directly to the command buffer, but is limited to 64k
// hence
// - we use 'BufferWithStaging', which has a staging buffer per swap index.
//   clearly this uses more host memory but solves above issues
// - we're trading command buffer space for staging buffers
// technically
// - in cases where we are copying small ammounts of data (<64k)
//   (eg. material, camera, lights. not: text, object matrices)
//   we can use a single staging buffer and just multiple device buffers
//   since we can use Buffer.Update() which inserts the data directly into the command buffer.
//   i've avoided this for now as it results in more classes.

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

        m_buffer.resize(numSwapIndex);
        for (size_t swapIndex = 0; swapIndex < numSwapIndex; swapIndex++)
        {
            m_buffer[swapIndex].Init(logicalDevice, bufferSize, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);

            if (debugName)
            {
                char name[256];
                sprintf_s(name, "%s-swapIndex%d-device", debugName, (int)swapIndex);
                m_buffer[swapIndex].m_deviceBuffer.SetDebugName(logicalDevice, name);

                sprintf_s(name, "%s-swapIndex%d-staging", debugName, (int)swapIndex);
                m_buffer[swapIndex].m_stagingBuffer.SetDebugName(logicalDevice, name);
            }
        }
    }

    void Done(LogicalDevice* logicalDevice)
    {
        for (std::vector<BufferWithStaging>::iterator iter = m_buffer.begin(); iter != m_buffer.end(); ++iter)
        {
            iter->Done(logicalDevice);
        }
    }

    void AddDescriptorWrite(DescriptorSetChain::DescriptorWrites& descriptorWrites, int bindingIndex, size_t swapIndex)
    {
        Buffer& deviceBuffer = m_buffer[swapIndex].m_deviceBuffer;
        descriptorWrites.SetUniformBuffer(
            bindingIndex, 
            deviceBuffer.Get(), 
            0, 
            deviceBuffer.GetSize() / m_numSlotsPerBuffer,
            m_dynamic);
    }

    void* MapStagingBuffer(LogicalDevice* logicalDevice, size_t swapIndex)
    {
        BufferWithStaging& bufferWithStaging = m_buffer[swapIndex];
        return bufferWithStaging.Map(logicalDevice, 0, bufferWithStaging.GetSize());
    }

    void UnmapStagingBufferAndCopy(LogicalDevice* logicalDevice, size_t swapIndex, CommandBuffer* commandBuffer, bool blocking)
    {
        BufferWithStaging& bufferWithStaging = m_buffer[swapIndex];
        bufferWithStaging.UnmapAndCopy(logicalDevice, commandBuffer, blocking);
    }

    bool m_dynamic;
    size_t m_numSlotsPerBuffer;
    std::vector<BufferWithStaging> m_buffer;
};

// as UniformBufferChain, but templated by type and supports a number of slots.
// slots are then addressed by supplying 'dynamic offsets' to [vk]BindDescriptorSets().
template<typename T, const int MaxSlots>
struct TypedUniformBufferChain : public UniformBufferChain
{
    void Init(LogicalDevice* logicalDevice, size_t numSwapIndex, bool dynamic, const char* debugName)
    {
        size_t uniformBufferAlignment = logicalDevice->GetUniformBufferAlignment();
        if (uniformBufferAlignment) // apparently alignment restriction is optional
            m_paddedSingleBufferSize = ((sizeof(T) + uniformBufferAlignment - 1) / uniformBufferAlignment) * uniformBufferAlignment;
        else
            m_paddedSingleBufferSize = sizeof(T);

        size_t allocSize = m_paddedSingleBufferSize * MaxSlots;
        UniformBufferChain::Init(logicalDevice, numSwapIndex, MaxSlots, allocSize, dynamic, debugName);
    }

    void Done(LogicalDevice* logicalDevice)
    {
        UniformBufferChain::Done(logicalDevice);
    }

    void BeginFrame(LogicalDevice* logicalDevice)
    {
        m_slotIndex = -1; // start at invalid index. you must Update() first
        m_mappedBuffer = (char*)MapStagingBuffer(logicalDevice, gVulkan.m_acquiredImageIndex);
    }

    void Update(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, const T& newData)
    {
        m_slotIndex++;
        assert(m_slotIndex < MaxSlots);

        char* dst = &m_mappedBuffer[m_slotIndex * m_paddedSingleBufferSize];
        memcpy(dst, &newData, sizeof(T));
    }

    size_t GetOffset() const
    {
        assertm(m_slotIndex >= 0, "you must Update() to write data before you attempt to reference it");
        return m_slotIndex * m_paddedSingleBufferSize;
    }

    void EndFrame(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, size_t swapIndex)
    {
        UnmapStagingBufferAndCopy(logicalDevice, swapIndex, commandBuffer, false);
    }

    // fixed data
    size_t  m_paddedSingleBufferSize;
    char*   m_mappedBuffer;

    // variable data
    int     m_slotIndex;
};