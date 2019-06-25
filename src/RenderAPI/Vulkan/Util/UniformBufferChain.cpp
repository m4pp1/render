#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"

void* UniformBufferChain::MapStagingBuffer(LogicalDevice* logicalDevice, size_t swapIndex)
{
    assert(m_mappedBuffer == nullptr);
    m_mappedBuffer = gVulkan.PFB_Alloc(m_bufferSize);
    return m_mappedBuffer;
}

void UniformBufferChain::UnmapStagingBufferAndCopy(LogicalDevice* logicalDevice, size_t swapIndex, CommandBuffer* commandBuffer, bool blocking)
{
    assert(m_mappedBuffer);
    gVulkan.PFB_CopyToBuffer(m_mappedBuffer, m_bufferSize, m_buffer[swapIndex]);
    m_mappedBuffer = nullptr;
}
