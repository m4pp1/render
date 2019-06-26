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
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Abstractions/Buffer.h"

// where possible favour TypedUniformBufferChain
// TODO: merge with VulkanGenericBuffer
struct UniformBufferChain
{
    // TODO: this could move to cpp
    void Init(LogicalDevice* logicalDevice, size_t numSwapIndex, size_t numSlotsPerBuffer, size_t bufferSize, VkBufferUsageFlagBits usageFlags, const char* debugName)
    {
        m_bufferSize = bufferSize;
        m_numSlotsPerBuffer = numSlotsPerBuffer;

        m_buffer.resize(numSwapIndex);
        for (size_t swapIndex = 0; swapIndex < numSwapIndex; swapIndex++)
        {
            m_buffer[swapIndex].InitStagingTarget(logicalDevice, bufferSize, usageFlags);

            if (debugName)
            {
                char name[256];
                sprintf_s(name, "%s-swapIndex%d", debugName, (int)swapIndex);
                m_buffer[swapIndex].SetDebugName(logicalDevice, name);
            }
        }
    }

    void Done(LogicalDevice* logicalDevice)
    {
        for (std::vector<Buffer>::iterator iter = m_buffer.begin(); iter != m_buffer.end(); ++iter)
        {
            iter->Done(logicalDevice);
        }
    }

    void* MapStagingBuffer(LogicalDevice* logicalDevice, size_t swapIndex);
    void UnmapStagingBufferAndCopy(LogicalDevice* logicalDevice, size_t swapIndex);

    size_t m_numSlotsPerBuffer;
    std::vector<Buffer> m_buffer;
    size_t m_bufferSize;
    void* m_mappedBuffer;
};

// as UniformBufferChain, but templated by type and supports a number of slots.
// slots are then addressed by supplying 'dynamic offsets' to [vk]BindDescriptorSets().
template<typename T>
struct TypedUniformBufferChain : public UniformBufferChain
{
    void Init(LogicalDevice* logicalDevice, const int maxSlots, size_t numSwapIndex, bool dynamic, VkBufferUsageFlagBits usageFlags, const char* debugName)
    {
        m_usageFlags = usageFlags;
        m_dynamic = dynamic;
        m_maxSlots = maxSlots;

        size_t uniformBufferAlignment = logicalDevice->GetUniformBufferAlignment();
        if (uniformBufferAlignment) // apparently alignment restriction is optional
            m_paddedSingleBufferSize = ((sizeof(T) + uniformBufferAlignment - 1) / uniformBufferAlignment) * uniformBufferAlignment;
        else
            m_paddedSingleBufferSize = sizeof(T);

        size_t allocSize = m_paddedSingleBufferSize * maxSlots;
        UniformBufferChain::Init(logicalDevice, numSwapIndex, maxSlots, allocSize, usageFlags, debugName);
    }

    void Done(LogicalDevice* logicalDevice)
    {
        UniformBufferChain::Done(logicalDevice);
    }

    void AddUniformBufferDescriptorWrite(DescriptorSetChain::DescriptorWrites& descriptorWrites, int bindingIndex, size_t swapIndex)
    {
        assert(m_usageFlags & VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        Buffer& deviceBuffer = m_buffer[swapIndex];
        descriptorWrites.SetUniformBuffer(
            bindingIndex,
            deviceBuffer.Get(),
            0,
            deviceBuffer.GetSize() / m_numSlotsPerBuffer,
            m_dynamic);
    }

    void AddStorageBufferDescriptorWrite(DescriptorSetChain::DescriptorWrites& descriptorWrites, int bindingIndex, size_t swapIndex)
    {
        assert(m_usageFlags & VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
        Buffer& deviceBuffer = m_buffer[swapIndex];
        descriptorWrites.SetStorageBuffer(
            bindingIndex,
            deviceBuffer.Get(),
            0,
            deviceBuffer.GetSize() / m_numSlotsPerBuffer,
            m_dynamic);
    }

    void BeginFrame(LogicalDevice* logicalDevice)
    {
        m_slotIndex = -1; // start at invalid index. you must Update() first
        MapStagingBuffer(logicalDevice, gVulkan.m_acquiredImageIndex);
    }

    void Update(LogicalDevice* logicalDevice, const T& newData)
    {
        m_slotIndex++;
        assert(m_slotIndex < m_maxSlots);

        char* dst = static_cast<char*>(m_mappedBuffer) + (m_slotIndex * m_paddedSingleBufferSize);
        memcpy(dst, &newData, sizeof(T));
    }

    size_t GetOffset() const
    {
        assertm(m_slotIndex >= 0, "you must Update() to write data before you attempt to reference it");
        return m_slotIndex * m_paddedSingleBufferSize;
    }

    void EndFrame(LogicalDevice* logicalDevice, size_t swapIndex)
    {
        UnmapStagingBufferAndCopy(logicalDevice, swapIndex);
    }

    // fixed data
    VkBufferUsageFlagBits   m_usageFlags;
    bool                    m_dynamic;
    size_t                  m_maxSlots;
    size_t                  m_paddedSingleBufferSize;

    // variable data
    int                     m_slotIndex;
};