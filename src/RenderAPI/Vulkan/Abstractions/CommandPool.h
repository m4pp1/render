// pools CommandBuffers

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#include "LogicalDevice.h"

class CommandPool
{
public:
    CommandPool(LogicalDevice* logicalDevice, VkCommandPoolCreateFlags flags)
        : m_logicalDevice(logicalDevice)
    {
        VkCommandPoolCreateInfo poolInfo = {};
        poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        poolInfo.queueFamilyIndex = m_logicalDevice->GetQueueIndex();
        poolInfo.flags = flags;

        VK_CHECK(vkCreateCommandPool(m_logicalDevice->GetDevice(), &poolInfo, nullptr, &m_vkCommandPool));
    }
    ~CommandPool()
    {
        vkDestroyCommandPool(m_logicalDevice->GetDevice(), m_vkCommandPool, nullptr);
    }

    VkCommandPool Get() { return m_vkCommandPool; }

private:
    LogicalDevice* m_logicalDevice;
    VkCommandPool m_vkCommandPool;
};
