// where possible all buffer updates happen via this class
// - Vulkan calls most of our functions
// - user classes call either of
//   - Alloc() and CopyToBuffer()
//   - CMD_QueueFrameUploadTo()
// design intention is
// - callers write to this 'per frame' staging buffer
//   and queue a copy via the copy command buffer
// - we copy that data to other buffers before rendering begins
// - using a single staging buffer avoids us having a tonne of (mostly small) staging buffers.
// beware
// - underlying code in Buffer uses vkCmdUpdateBuffer
//   which writes data directly to the command buffer, but is limited to 64k

#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Abstractions/Buffer.h"

class PerFrameBuffer
{
public:
    void Init(LogicalDevice* logicalDevice, const size_t numSwap, const size_t bufferSize)
    {
        m_logicalDevice = logicalDevice;
        m_bufferSize = bufferSize;

        m_perFrame.resize(numSwap);
        int i = 0;
        for (Buffer& buffer : m_perFrame)
        {
            char name[256];
            sprintf(name, "perFrame%d", i++);

            buffer.InitStaging(logicalDevice, name, bufferSize);

            buffer.SetDebugName(m_logicalDevice, name); // TODO: rework-debug-name
        }

        m_swapIndex = InvalidSwapIndex;
        m_commandBuffer = nullptr;
    }

    void Done()
    {
        for (Buffer& buffer : m_perFrame)
            buffer.Done(m_logicalDevice);
    }

    void BeginFrame(const size_t swapIndex, CommandBuffer* commandBuffer)
    {
        assert(m_swapIndex == InvalidSwapIndex);
        m_swapIndex = swapIndex;
        m_commandBuffer = commandBuffer;

        Buffer& buffer = m_perFrame[swapIndex];
        m_pfbStart = m_pfbWrite = (byte*)buffer.Map(m_logicalDevice, 0, m_bufferSize);
        m_pfbEnd = m_pfbStart + m_bufferSize;
    }

    void* Alloc(const size_t dataSize)
    {
        assert(m_swapIndex != InvalidSwapIndex);

        void* returnBuffer = m_pfbWrite;

        assert(m_pfbWrite + dataSize <= m_pfbEnd); // exhausted buffer, at time of writing there is only one, it's size is defined by PerFrameBufferSize

        m_pfbWrite += dataSize;

        return returnBuffer;
    }

    void CopyToBuffer(void* pfb, const size_t dataSize, Buffer& destBuffer)
    {
        assert(m_swapIndex != InvalidSwapIndex);

        Buffer& buffer = m_perFrame[m_swapIndex];
        VkDeviceSize offset = static_cast<byte*>(pfb) - m_pfbStart;

        Buffer::CopyNoWait(m_commandBuffer, m_logicalDevice, buffer, offset, destBuffer, 0, dataSize);
    }

    void CMD_QueueFrameUploadTo(const byte* dataSrc, const size_t dataSize, Buffer& destBuffer)
    {
        void* pfb = Alloc(dataSize);
        memcpy(pfb, dataSrc, dataSize);

        CopyToBuffer(pfb, dataSize, destBuffer);
    }

    void PFB_EndFrame()
    {
        assert(m_swapIndex != InvalidSwapIndex);

        Buffer& buffer = m_perFrame[m_swapIndex];
        buffer.Unmap(m_logicalDevice);

        m_swapIndex = InvalidSwapIndex;
        m_commandBuffer = nullptr;
    }

private:
    const size_t        InvalidSwapIndex = (size_t)-1;

    LogicalDevice*      m_logicalDevice;
    size_t              m_bufferSize;
    std::vector<Buffer> m_perFrame;

    size_t              m_swapIndex;
    CommandBuffer*      m_commandBuffer;
    byte*               m_pfbStart;
    byte*               m_pfbWrite;
    byte*               m_pfbEnd;
};