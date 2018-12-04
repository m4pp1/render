#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#include "LogicalDevice.h"

class CommandBuffer;
class LogicalDevice;

struct Buffer
{
	void Init(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, const void* inData, const VkDeviceSize inDataSize, const VkBufferUsageFlagBits bufferFlags); // normal use case
	void InitCopy(LogicalDevice* logicalDevice, const void* inData, const VkDeviceSize inDataSize, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties);
	void InitBase(LogicalDevice* logicalDevice, VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties);

	void Done(LogicalDevice* logicalDevice);

    // main map interface: requires host sync via Wait call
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

    static void CopyNoWait(CommandBuffer* commandBuffer, LogicalDevice* logicalDevice, const Buffer& srcBuffer, Buffer& dstBuffer, VkDeviceSize size);
	static void CopyAndWait(CommandBuffer* commandBuffer, LogicalDevice* logicalDevice, const Buffer& srcBuffer, Buffer& dstBuffer, VkDeviceSize size);

    // secondary update interface: queued, can only be used outside a render pass
    // note: vkCmdUpdateBuffer() injects the data into the command buffer, so has a limit of 64k.
    // afaik we can workaround this using an uber-buffer and vkCmdCopyBuffer() instead.
    void Update(VkCommandBuffer vkCommandBuffer, const void* pInData)
    {
        vkCmdUpdateBuffer(vkCommandBuffer, m_vkBuffer, 0, m_size, pInData);
    }

    VkBuffer Get() const { return m_vkBuffer; }

	VkBuffer		m_vkBuffer;
	VkDeviceMemory	m_vkMemory;
    VkDeviceSize    m_size;
};
