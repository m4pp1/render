// intended for data which *isn't* updated every frame, eg. material changes, bone matrices
// - we use PerFrameBuffer for staging & copy
// to update
// - Map() returns cpu buffer
// - Unmap() sets dirty for ALL swapIndex
// every-frame
// - if IsDirty(), call Upload() which will copy cpu buffer to staging buffer
//   then queue a copy from the staging buffer to the live buffer

#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Abstractions/DescriptorSetChain.h"
#include "RenderAPI/Vulkan/Util/PerFrameBuffer.h"

// to me, this shouldn't work:
// - skipping Upload() causes objects to stand still, which i guess makes sense, 
//   because all frames use the same data (rather than cycling through n)
// - but why doesn't it cause problems with frames in flight?
//   surely each frame in flight corrupts the buffer?
// i'm leaving it off because, despite it working, it freaks me out :O
//#define DEBUG_PFB_USE_ONE_BUFFER

class VulkanOptionalUpdatePerFrameBuffer
{
public:
    VulkanOptionalUpdatePerFrameBuffer();

    void Init(LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const VkBufferUsageFlagBits usageFlags, byte* initialData, const size_t size, const char* name)
    {
        assert(!m_hostCurrData);
        m_hostCurrData = new byte[size];
        m_hostDataSize = size;

        char perFrameName[256];
        #ifdef DEBUG_PFB_USE_ONE_BUFFER
        m_buffer.InitStagingTarget(logicalDevice, size, usageFlags);

        sprintf(perFrameName, "%s-%llx", name, (uint64_t)m_buffer.m_vkBuffer);
        m_buffer.SetDebugName(logicalDevice, perFrameName);
        #else
        int i = 0;
        for (PerFrame& perFrame : m_perFrame)
        {
            sprintf(perFrameName, "%s-%d-%llx", name, i++, (uint64_t)perFrame.m_buffer.m_vkBuffer);

            perFrame.m_buffer.InitStagingTarget(logicalDevice, perFrameName, size, usageFlags);

            //sprintf(perFrameName, "%s-%d-%llx", name, i, (uint64_t)perFrame.m_buffer.m_vkBuffer);
            perFrame.m_buffer.SetDebugName(logicalDevice, perFrameName); // TODO: rework-debug-name
        }
        #endif

        if (initialData)
        {
            memcpy(m_hostCurrData, initialData, size);

            Buffer staging;
            staging.InitStaging(logicalDevice, "VulkanOptionalUpdatePerFrameBuffer temp staging", size);

            byte* dst = (byte*)staging.Map(logicalDevice, 0, size);
            memcpy(dst, initialData, size);
            staging.Unmap(logicalDevice);

            #ifdef DEBUG_PFB_USE_ONE_BUFFER
            Buffer::CopyAndWait(tempCommandBuffer, logicalDevice, staging, 0, m_buffer, 0, size);
            #else
            for (PerFrame& perFrame : m_perFrame)
                Buffer::CopyAndWait(tempCommandBuffer, logicalDevice, staging, 0, perFrame.m_buffer, 0, size);
            #endif

            staging.Done(logicalDevice);
        }
    }

    void Done(LogicalDevice* logicalDevice)
    {
        #ifdef DEBUG_PFB_USE_ONE_BUFFER
        m_buffer.Done(logicalDevice);
        #else
        for (PerFrame& perFrame : m_perFrame)
            perFrame.m_buffer.Done(logicalDevice);
        #endif

        delete[] m_hostCurrData;
    }

    byte* Map()
    {
        return m_hostCurrData;
    }

    void Unmap()
    {
        #ifdef DEBUG_PFB_USE_ONE_BUFFER
        for (auto& dirty : m_dirty)
            dirty = true;
        #else
        for (PerFrame& perFrame : m_perFrame)
            perFrame.m_dirty = true;
        #endif
    }

    const bool IsDirty(size_t swapIndex) const
    {
        #ifdef DEBUG_PFB_USE_ONE_BUFFER
        return m_dirty[swapIndex];
        #else
        return m_perFrame[swapIndex].m_dirty;
        #endif
    }

    template<DescriptorSetChain::BufferType T>
    void ChainWrite(DescriptorSetChain::ChainWrites& chainWrites, int bindingIndex)
    {
        std::vector<DescriptorSetChain::ChainWrites::Buffer> buffers;
        buffers.resize(m_perFrame.size());

        for(int i = 0; i < m_perFrame.size(); ++i)
        {
            const PerFrame& perFrame = m_perFrame[i];
            DescriptorSetChain::ChainWrites::Buffer& buffer = buffers[i];

            buffer.vkBuffer = perFrame.m_buffer.Get();
            buffer.offset = 0;
            buffer.size = perFrame.m_buffer.GetSize();
        }

        chainWrites.SetBuffer<T>(bindingIndex, buffers, false);
    }

    void ChainWriteUniformBuffer(DescriptorSetChain::ChainWrites& chainWrites, int bindingIndex) { ChainWrite<DescriptorSetChain::BufferType_Uniform>(chainWrites, bindingIndex); }
    void ChainWriteStorageBuffer(DescriptorSetChain::ChainWrites& chainWrites, int bindingIndex) { ChainWrite<DescriptorSetChain::BufferType_Storage>(chainWrites, bindingIndex); }

    void WriteUniformBufferDescriptor(DescriptorSetChain::DescriptorWrites& descriptorWrites, const int bindingIndex, const size_t swapIndex)
    {
        #ifdef DEBUG_PFB_USE_ONE_BUFFER
        Buffer& buffer = m_buffer;
        #else
        Buffer& buffer = m_perFrame[swapIndex].m_buffer;
        #endif

        descriptorWrites.SetUniformBuffer(
            bindingIndex,
            buffer.Get(),
            0,
            buffer.GetSize(),
            false);
    }

    void WriteStorageBufferDescriptor(DescriptorSetChain::DescriptorWrites& descriptorWrites, const int bindingIndex, const size_t swapIndex)
    {
#ifdef DEBUG_PFB_USE_ONE_BUFFER
    Buffer& buffer = m_buffer;
#else
    Buffer& buffer = m_perFrame[swapIndex].m_buffer;
#endif

    descriptorWrites.SetStorageBuffer(
        bindingIndex,
        buffer.Get(),
        0,
        buffer.GetSize(),
        false);
    }

    void Upload(PerFrameBuffer& perFrameBuffer, const size_t swapIndex)
    {
        #ifdef DEBUG_PFB_USE_ONE_BUFFER
        assert(m_dirty[swapIndex]);
        perFrameBuffer.CMD_QueueFrameUploadTo(m_hostCurrData, m_hostDataSize, m_buffer);
        m_dirty[swapIndex] = false;
        #else
        PerFrame& perFrame = m_perFrame[swapIndex];
        assert(perFrame.m_dirty);
        perFrameBuffer.CMD_QueueFrameUploadTo(m_hostCurrData, m_hostDataSize, perFrame.m_buffer);

        perFrame.m_dirty = false;
        #endif
    }

    const VkBuffer Get(const uint32_t swapIndex) const
    {
        #ifdef DEBUG_PFB_USE_ONE_BUFFER
        const Buffer& buffer = m_buffer;
        #else
        const Buffer& buffer = m_perFrame[swapIndex].m_buffer;
        #endif
        return buffer.m_vkBuffer; 
    }

private:
    #ifdef DEBUG_PFB_USE_ONE_BUFFER
    Buffer m_buffer;
    std::vector<bool> m_dirty;
    #else
    struct PerFrame
    {
        Buffer  m_buffer;
        bool    m_dirty;
    };
    std::vector<PerFrame> m_perFrame;
    #endif
    
    byte*  m_hostCurrData;
    size_t m_hostDataSize;
};
