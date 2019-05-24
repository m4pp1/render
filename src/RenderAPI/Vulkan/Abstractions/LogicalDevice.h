#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#include "Queue.h"

class WindowSurface;

class LogicalDevice
{
public:
    LogicalDevice();

    void Init(VkPhysicalDevice vkPhysicalDevice, WindowSurface* windowSurface, const bool enableValidationLayers);
    void Done();

    VkDeviceMemory Alloc(const VkMemoryRequirements& memRequirements, VkMemoryPropertyFlags properties);
    void Free(VkDeviceMemory vkMemory) { vkFreeMemory(m_vkDevice, vkMemory, nullptr); }

    VkPhysicalDevice GetPhysicalDevice() const { return m_vkPhysicalDevice; }
    VkDevice GetDevice() const { return m_vkDevice; }
    Queue* GetQueue() { return &m_graphicsAndPresentQueue; }
    uint32_t GetQueueIndex() const { return m_graphicsAndPresentQueueIndex; }
    const size_t GetUniformBufferAlignment() const { return m_uniformBufferAlignment; }

    void SetObjectName(VkDebugReportObjectTypeEXT objectType, uint64_t object, const char* name);

private:
    VkDevice CreateLogicalDevice(VkPhysicalDevice vkPhysicalDevice, WindowSurface* windowSurface, const bool enableValidationLayers);

    VkPhysicalDevice m_vkPhysicalDevice;
    size_t m_uniformBufferAlignment;

    VkDevice m_vkDevice;
    VkQueue m_vkQueue;

    uint32_t m_graphicsAndPresentQueueIndex;
    Queue m_graphicsAndPresentQueue;

    PFN_vkDebugMarkerSetObjectNameEXT m_setObjectNameFunc;
};
