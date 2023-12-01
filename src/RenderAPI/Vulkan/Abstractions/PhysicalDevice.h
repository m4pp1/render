// PhysicalDevices: enumerable prior to creatinging a LogicalDevice
// still useful after that point, primarily for caps (notably SwapChainSupport and vkGetPhysicalDeviceMemoryProperties)

// TODO: this file seems quite dependant

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#ifdef ANDROID
// TODO: fix DeviceOptions.h SRGB dependency
#else
#include "RenderAPI/DeviceOptions.h"
#endif

namespace PhysicalDevice
{
    void GatherLayerProperties(VkPhysicalDevice vkPhysicalDevice, std::vector<VkLayerProperties>& layerProperties);
    void GatherExtensionProperties(VkPhysicalDevice vkPhysicalDevice, const char* layerNameOrNull, std::vector<VkExtensionProperties>& extensionProperties);

    VkPhysicalDevice Find(VkInstance vkInstance, VkSurfaceKHR vkSurface);

    struct Properties
    {
        void GatherFromDeviceQuery(VkPhysicalDevice vkPhysicalDevice);
        void SetDeviceFeatures(VkPhysicalDeviceFeatures& features);

        struct Support
        {
            bool m_samplerAnisotropy;
            bool m_shaderClipDistance;      // for Landscape
            bool m_textureCompressionBC;    // for Alex (and likely Landscape)
            bool fillModeNonSolid;          // for debug
        } m_support;
        size_t m_uniformBufferAlignment;
        size_t m_maxBoundDescriptorSets;
    };
}
