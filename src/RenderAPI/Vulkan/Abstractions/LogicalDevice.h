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

    static const uint32_t EnabledExtensions_ShaderNonSemanticInfo = 0x0001;
    static const uint32_t EnabledExtensions_Maintenence4          = 0x0002;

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
    uint32_t GetTimestampValidBits() const { return m_timestampValidBits; }

    const PhysicalDevice::Properties& GetProperties() const { return m_properties; }
    const uint32_t GetEnabledExtensions() const { return m_enabledExtensions; }

private:
    VkPhysicalDevice m_vkPhysicalDevice;

    SRGBFlags m_srgbFlags;
    PhysicalDevice::Properties m_properties;
    uint32_t m_enabledExtensions;
    Allocator m_allocator;

    VkDevice m_vkDevice;
    VkQueue m_vkQueue;

    uint32_t m_graphicsAndPresentQueueIndex;
    uint32_t m_timestampValidBits;
    Queue m_graphicsAndPresentQueue;
};
