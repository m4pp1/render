#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#include "LogicalDevice.h"

class CommandBuffer;
class LogicalDevice;
enum HeapType;

// Buffer: generic interface can be configured as host mappable or device memory.
// - since you can only write to device memory via host mappable memory, Init() goes via a temporary staging buffer.
//   and Map()/Update will only work for host mappable memory.
// - note the two update interfaces, neither can be used during a render pass (afaik: on a command buffer which is in a render pass)
struct Buffer
{
    void Init(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, const char* name, const void* inData, const VkDeviceSize inDataSize, const VkBufferUsageFlagBits bufferFlags); // normal use case
    void InitCopy(LogicalDevice* logicalDevice, const char* name, const void* inData, const VkDeviceSize inDataSize, VkBufferUsageFlags usage, HeapType allocType);
    void InitBase(LogicalDevice* logicalDevice, const char* name, VkDeviceSize size, VkBufferUsageFlags usage, HeapType allocType);

    void InitStaging(LogicalDevice* logicalDevice, const char* name, VkDeviceSize size)
    {
        InitBase(logicalDevice, name, size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, HeapType_Staging);
    }
    void InitStagingTarget(LogicalDevice* logicalDevice, const char* name, VkDeviceSize size, const VkBufferUsageFlagBits bufferFlags)
    {
        InitBase(logicalDevice, name, size, VK_BUFFER_USAGE_TRANSFER_DST_BIT | bufferFlags, HeapType_Device);
    }

    void Done(LogicalDevice* logicalDevice);

    // main update interface: 
    // - map, write data, unmap, copy
    // - copy mechanisms use vkCmdCopyBuffer() which can handle >64k
    void* Map(LogicalDevice* logicalDevice, const int offset, const VkDeviceSize inDataSize)
    {
        void* mappedData;
        VK_CHECK(vkMapMemory(logicalDevice->GetDevice(), m_vkMemory, offset, inDataSize, 0, &mappedData));

        return mappedData;
    }
    void Unmap(LogicalDevice* logicalDevice)
    {
        vkUnmapMemory(logicalDevice->GetDevice(), m_vkMemory);
    }
    static void CopyNoWait (CommandBuffer* commandBuffer, LogicalDevice* logicalDevice, const Buffer& srcBuffer, const VkDeviceSize srcOffset, Buffer& dstBuffer, const VkDeviceSize dstOffset, VkDeviceSize size);
    static void CopyAndWait(CommandBuffer* commandBuffer, LogicalDevice* logicalDevice, const Buffer& srcBuffer, const VkDeviceSize srcOffset, Buffer& dstBuffer, const VkDeviceSize dstOffset, VkDeviceSize size);

    // secondary update interface:
    // - update data from supplied buffer
    // - supplied data is inserted directly into the command buffer, which avoids the need for a staging buffer
    //   but has a limit of 64k.
    void Update(VkCommandBuffer vkCommandBuffer, const void* pInData)
    {
        vkCmdUpdateBuffer(vkCommandBuffer, m_vkBuffer, 0, m_size, pInData);
    }

    void SetDebugName(LogicalDevice* logicalDevice, const char* name)
    {
        logicalDevice->SetObjectName(VK_DEBUG_REPORT_OBJECT_TYPE_BUFFER_EXT, (uint64_t)m_vkBuffer, name);
        logicalDevice->SetObjectName(VK_DEBUG_REPORT_OBJECT_TYPE_DEVICE_MEMORY_EXT, (uint64_t)m_vkMemory, name);
    }

    VkBuffer Get() const { return m_vkBuffer; }
    VkDeviceSize GetSize() const { return m_size; }

    VkBuffer		m_vkBuffer;
    VkDeviceMemory	m_vkMemory;
    VkDeviceSize    m_size;
};

// BufferWithStaging: intended as a dynamic buffer, so the staging buffer persists.
// - we always Map() via the staging buffer and can then copy to the device buffer (providing we do so outside a RenderPass)
// - we can avoid 'blocking' if we aren't in a render pass
struct BufferWithStaging
{
    void Init(LogicalDevice* logicalDevice, const char* name, VkDeviceSize size, const VkBufferUsageFlagBits bufferFlags)
    {
        m_stagingBuffer.InitStaging(logicalDevice, name, size);
        m_deviceBuffer.InitStagingTarget(logicalDevice, name, size, bufferFlags);
    }

    void Done(LogicalDevice* logicalDevice)
    {
        m_stagingBuffer.Done(logicalDevice);
        m_deviceBuffer.Done(logicalDevice);
    }

    void* Map(LogicalDevice* logicalDevice, const int offset, const VkDeviceSize inDataSize)
    {
        return m_stagingBuffer.Map(logicalDevice, offset, inDataSize);
    }

    void UnmapAndCopy(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, bool blocking)
    {
        m_stagingBuffer.Unmap(logicalDevice);
        if (blocking)
            Buffer::CopyAndWait(commandBuffer, logicalDevice, m_stagingBuffer, 0, m_deviceBuffer, 0, m_stagingBuffer.m_size);
        else
            Buffer::CopyNoWait (commandBuffer, logicalDevice, m_stagingBuffer, 0, m_deviceBuffer, 0, m_stagingBuffer.m_size);
    }

    VkBuffer Get() const { return m_deviceBuffer.Get(); }
    VkDeviceSize GetSize() const { return m_stagingBuffer.m_size; }

    Buffer          m_deviceBuffer;
    Buffer          m_stagingBuffer;
};