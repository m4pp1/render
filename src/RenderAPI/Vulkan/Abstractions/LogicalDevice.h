#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#include "PhysicalDevice.h"
#include "Queue.h"
#include "Alloc.h"

class WindowSurface;

class LogicalDevice
{
public:
    LogicalDevice();

    struct SRGBFlags
    {
        bool    m_imageFormats;
        bool    m_present;
    };

    void Init(VkPhysicalDevice vkPhysicalDevice, WindowSurface* windowSurface, const SRGBFlags& srgbFlags, const bool enableValidationLayers);
    void Done();

    const SRGBFlags& GetSRGBFlags() const { return m_srgbFlags; }
    void GetMemStats(MemStats& memStats) const { m_allocator.GetMemStats(memStats); }
    VkDeviceMemory Alloc(const VkMemoryRequirements& memRequirements, HeapType allocType, const char* name) { return m_allocator.Alloc(memRequirements, allocType, name); }
    void Free(VkDeviceMemory vkMemory) { m_allocator.Free(vkMemory); }

    VkPhysicalDevice GetPhysicalDevice() const { return m_vkPhysicalDevice; }
    VkDevice GetDevice() const { return m_vkDevice; }
    Queue* GetQueue() { return &m_graphicsAndPresentQueue; }
    uint32_t GetQueueIndex() const { return m_graphicsAndPresentQueueIndex; }

    const PhysicalDevice::Properties& GetProperties() const { return m_properties; }

    void SetObjectName(VkObjectType objectType, uint64_t object, const char* name);

private:
    VkDevice CreateLogicalDevice(VkPhysicalDevice vkPhysicalDevice, WindowSurface* windowSurface, const bool enableValidationLayers);

    VkPhysicalDevice m_vkPhysicalDevice;

    SRGBFlags m_srgbFlags;
    PhysicalDevice::Properties m_properties;

    Allocator m_allocator;

    VkDevice m_vkDevice;
    VkQueue m_vkQueue;

    uint32_t m_graphicsAndPresentQueueIndex;
    Queue m_graphicsAndPresentQueue;

    PFN_vkSetDebugUtilsObjectNameEXT m_debugUtilsSetObjectNameFunc;
    PFN_vkDebugMarkerSetObjectNameEXT m_debugMarkerSetObjectNameFunc;
};
