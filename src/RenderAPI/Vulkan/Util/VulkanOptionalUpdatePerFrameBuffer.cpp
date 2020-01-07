#include "stdafx.h"
#include "RenderAPI/Vulkan/Util/VulkanOptionalUpdatePerFrameBuffer.h"
#include "RenderAPI/Vulkan/Vulkan.h"

VulkanOptionalUpdatePerFrameBuffer::VulkanOptionalUpdatePerFrameBuffer()
    : m_hostCurrData(nullptr)
    , m_hostDataSize(0)
{
    const size_t numSwap = gVulkan.m_swapChain.GetNum();

#ifdef DEBUG_PFB_USE_ONE_BUFFER
    m_dirty.resize(numSwap);
#else
    m_perFrame.resize(numSwap);
#endif
}
