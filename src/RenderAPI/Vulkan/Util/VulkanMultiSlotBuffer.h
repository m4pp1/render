// multi-swapchain buffer for data which is *always* set per-frame
// - we use PerFrameBuffer for staging & copy
// - we expose multiple 'slots', so caller can write data multiple times per frame,
//   then likely use dynamic offsets to identify which to use

#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Abstractions/Buffer.h"
#include "RenderAPI/Vulkan/Util/PerFrameBuffer.h"

// typeless base class, prefer use of a derived type
class VulkanMultiSlotBufferBase
{
public:
    void Init(LogicalDevice* logicalDevice, size_t numSwapIndex, size_t bufferSize, VkBufferUsageFlagBits usageFlags, const char* debugName)
    {
        m_bufferSize = bufferSize;

        m_buffer.resize(numSwapIndex);
        for (size_t swapIndex = 0; swapIndex < numSwapIndex; swapIndex++)
        {
            char name[256];
            sprintf(name, "%s-swapIndex%d", debugName, (int)swapIndex);

            m_buffer[swapIndex].InitStagingTarget(logicalDevice, debugName, bufferSize, usageFlags);

            if (debugName)
            {
                //char name[256];
                //sprintf(name, "%s-swapIndex%d", debugName, (int)swapIndex);
                m_buffer[swapIndex].SetDebugName(logicalDevice, name); // TODO: rework-debug-name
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

    void* MapStagingBuffer(PerFrameBuffer& perFrameBuffer, size_t swapIndex)
    {
        assert(m_mappedBuffer == nullptr);
        m_mappedBuffer = perFrameBuffer.Alloc(m_bufferSize);
        return m_mappedBuffer;
    }

    void UnmapStagingBufferAndCopy(PerFrameBuffer& perFrameBuffer, size_t swapIndex)
    {
        assert(m_mappedBuffer);
        perFrameBuffer.CopyToBuffer(m_mappedBuffer, m_bufferSize, m_buffer[swapIndex]);
        m_mappedBuffer = nullptr;
    }

protected:
    std::vector<Buffer> m_buffer;
    size_t m_bufferSize;
    void* m_mappedBuffer;
};

// as UniformBufferChain, but templated by type and supports a number of slots.
// slots are then addressed by supplying 'dynamic offsets' to [vk]BindDescriptorSets().
template<typename T>
class VulkanMultiSlotBuffer : public VulkanMultiSlotBufferBase
{
public:
    void Init(LogicalDevice* logicalDevice, const int maxSlots, size_t numSwapIndex, bool dynamic, VkBufferUsageFlagBits usageFlags, const char* debugName)
    {
        m_usageFlags = usageFlags;
        m_dynamic = dynamic;
        m_maxSlots = maxSlots;

        size_t uniformBufferAlignment = logicalDevice->GetProperties().m_uniformBufferAlignment;
        if (uniformBufferAlignment) // apparently alignment restriction is optional
            m_paddedSingleBufferSize = ((sizeof(T) + uniformBufferAlignment - 1) / uniformBufferAlignment) * uniformBufferAlignment;
        else
            m_paddedSingleBufferSize = sizeof(T);

        size_t allocSize = m_paddedSingleBufferSize * maxSlots;
        VulkanMultiSlotBufferBase::Init(logicalDevice, numSwapIndex, allocSize, usageFlags, debugName);
    }

    void Done(LogicalDevice* logicalDevice)
    {
        VulkanMultiSlotBufferBase::Done(logicalDevice);
    }

    template<DescriptorSetChain::BufferType TBufferType>
    void ChainWrite(DescriptorSetChain::ChainWrites& chainWrites, int bindingIndex)
    {
        assert(m_buffer.size() == chainWrites.m_writes.size());

        for (size_t i = 0; i < m_buffer.size(); ++i)
        {
            DescriptorSetChain::DescriptorWrites& writes = chainWrites.m_writes[i];

            switch (TBufferType)
            {
            case DescriptorSetChain::BufferType_Uniform:
                AddUniformBufferDescriptorWrite(writes, bindingIndex, i);
                break;
            case DescriptorSetChain::BufferType_Storage:
                AddStorageBufferDescriptorWrite(writes, bindingIndex, i);
                break;
            }
        }
    }

    void ChainWriteUniformBuffer(DescriptorSetChain::ChainWrites& chainWrites, int bindingIndex) { ChainWrite<DescriptorSetChain::BufferType_Uniform>(chainWrites, bindingIndex); }
    void ChainWriteStorageBuffer(DescriptorSetChain::ChainWrites& chainWrites, int bindingIndex) { ChainWrite<DescriptorSetChain::BufferType_Storage>(chainWrites, bindingIndex); }

    void AddUniformBufferDescriptorWrite(DescriptorSetChain::DescriptorWrites& descriptorWrites, int bindingIndex, size_t swapIndex)
    {
        assert(m_usageFlags & VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        Buffer& deviceBuffer = m_buffer[swapIndex];
        descriptorWrites.SetUniformBuffer(
            bindingIndex,
            deviceBuffer.Get(),
            0,
            deviceBuffer.GetSize() / m_maxSlots,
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
            deviceBuffer.GetSize() / m_maxSlots,
            m_dynamic);
    }

    void BeginFrame(PerFrameBuffer& perFrameBuffer, size_t swapIndex)
    {
        m_slotIndex = -1; // start at invalid index. you must Update() first
        MapStagingBuffer(perFrameBuffer, swapIndex);
    }

    void Update(LogicalDevice* logicalDevice, const T& newData)
    {
        m_slotIndex++;
        assert(m_slotIndex < (int)m_maxSlots);

        char* dst = static_cast<char*>(m_mappedBuffer) + (m_slotIndex * m_paddedSingleBufferSize);
        memcpy(dst, &newData, sizeof(T));
    }

    size_t GetOffset() const
    {
        assertm(m_slotIndex >= 0, "you must Update() to write data before you attempt to reference it");
        return m_slotIndex * m_paddedSingleBufferSize;
    }

    void EndFrame(PerFrameBuffer& perFrameBuffer, size_t swapIndex)
    {
        UnmapStagingBufferAndCopy(perFrameBuffer, swapIndex);
    }

private:
    // fixed data
    VkBufferUsageFlagBits   m_usageFlags;
    bool                    m_dynamic;
    size_t                  m_maxSlots;
    size_t                  m_paddedSingleBufferSize;

    // variable data
    int                     m_slotIndex;
};