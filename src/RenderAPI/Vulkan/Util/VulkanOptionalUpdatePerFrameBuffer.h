// hopefully will replace the UniformBufferChain usages in Material and BoneMatrices
// and be usable inside VulkanGenericBuffer (replacing it's dynamic block)

#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"

class VulkanOptionalUpdatePerFrameBuffer
{
public:
    VulkanOptionalUpdatePerFrameBuffer()
        : m_hostCurrData(nullptr)
        , m_hostDataSize(0)
    {
        m_dirty.resize(gVulkan.m_swapChain.GetNum());
    }

    ~VulkanOptionalUpdatePerFrameBuffer()
    {
    }

    void Init(const VkBufferUsageFlagBits usageFlags, const size_t size, const char* name)
    {
        assert(!m_hostCurrData);
        m_hostCurrData = new BYTE[size];
        m_hostDataSize = size;

        m_buffer.InitStagingTarget(&gVulkan.m_logicalDevice, size, usageFlags);
        m_buffer.SetDebugName(&gVulkan.m_logicalDevice, name);
    }

    void Done()
    {
        m_buffer.Done(&gVulkan.m_logicalDevice);
        delete[] m_hostCurrData;
    }

    BYTE* Map()
    {
        return m_hostCurrData;
    }

    void Unmap()
    {
        for (auto& dirty : m_dirty)
            dirty = true;
    }

    const bool IsDirty(size_t swapIndex) const { return m_dirty[swapIndex]; }

    void Upload(DescriptorSetChain::DescriptorWrites& descriptorWrites, int bindingIndex, size_t swapIndex)
    {
        assert(m_dirty[swapIndex]);

        gVulkan.CMD_QueueFrameUploadTo(m_hostCurrData, m_hostDataSize, m_buffer);

        descriptorWrites.SetUniformBuffer(
            bindingIndex,
            m_buffer.Get(),
            0,
            m_buffer.GetSize(),
            false);

        m_dirty[swapIndex] = false;
    }

private:
    Buffer m_buffer;
    BYTE* m_hostCurrData;
    size_t m_hostDataSize;
    std::vector<bool> m_dirty;
};
