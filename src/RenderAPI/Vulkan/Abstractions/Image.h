#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

class LogicalDevice;
class CommandBuffer;
class Queue;

struct Image
{
	void InitFromFile(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, const char* filename);
	void InitDepthBuffer(LogicalDevice* logicalDevice, uint32_t width, uint32_t height);
	void Done(LogicalDevice* logicalDevice);

	void TransitionImageLayout(VkCommandBuffer commandBuffer, VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout, VkImageAspectFlagBits aspectFlags);

	VkImage			vkImage;
	VkDeviceMemory	vkMemory;
	int				m_width, m_height;
	VkFormat		m_format;

	static const VkFormat sDepthFormat = VK_FORMAT_D24_UNORM_S8_UINT;

private:
	void Init(LogicalDevice* logicalDevice, uint32_t width, uint32_t height, VkFormat format, VkImageUsageFlagBits usage);
};