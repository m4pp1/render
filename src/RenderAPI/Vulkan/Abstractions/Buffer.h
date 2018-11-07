#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

class CommandBuffer;
class LogicalDevice;

struct Buffer
{
	void Init(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, const void* inData, const VkDeviceSize inDataSize, const VkBufferUsageFlagBits bufferFlags); // normal use case
	void InitCopy(LogicalDevice* logicalDevice, const void* inData, const VkDeviceSize inDataSize, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties);
	void InitBase(LogicalDevice* logicalDevice, VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties);

	void Done(LogicalDevice* logicalDevice);

	void* Map(VkDevice vkLogicalDevice, const int offset, const VkDeviceSize inDataSize)
	{
		void* mappedData;
		VK_CHECK(vkMapMemory(vkLogicalDevice, vkMemory, offset, inDataSize, 0, &mappedData));

		return mappedData;
	}
	void Unmap(VkDevice vkLogicalDevice)
	{
		vkUnmapMemory(vkLogicalDevice, vkMemory);
	}


    static void CopyNoWait(CommandBuffer* commandBuffer, LogicalDevice* logicalDevice, const Buffer& srcBuffer, Buffer& dstBuffer, VkDeviceSize size);
	static void CopyAndWait(CommandBuffer* commandBuffer, LogicalDevice* logicalDevice, const Buffer& srcBuffer, Buffer& dstBuffer, VkDeviceSize size);

	VkBuffer		vkBuffer;
	VkDeviceMemory	vkMemory;
    VkDeviceSize    m_size;
};
