#include "stdafx.h"
#include "PhysicalDevice.h"
#include "System/Log.h"

//#define DEBUG_DUMP_INSTANCE_EXTENSIONS
//#define DEBUG_DUMP_DEVICE_EXTENSIONS

VkPhysicalDevice PhysicalDevice::Find(VkInstance vkInstance, VkSurfaceKHR vkSurface)
{
#ifdef DEBUG_DUMP_INSTANCE_EXTENSIONS
    {
        // global device extensions (ie. not connected to a layer)
        Log("Global instance extensions:\n");

        uint32_t propertyCount;
        vkEnumerateInstanceExtensionProperties(nullptr, &propertyCount, nullptr);
        std::vector<VkExtensionProperties> extensions(propertyCount);
        vkEnumerateInstanceExtensionProperties(nullptr, &propertyCount, extensions.data());

        for (uint32_t j = 0; j < propertyCount; ++j)
            Log("- %s#%d\n", extensions[j].extensionName, extensions[j].specVersion);

        // vkEnumerateDeviceLayerProperties for given layer
        uint32_t layerPropertyCount;
        vkEnumerateInstanceLayerProperties(&layerPropertyCount, nullptr);
        std::vector<VkLayerProperties> layerProperties(layerPropertyCount);
        vkEnumerateInstanceLayerProperties(&layerPropertyCount, layerProperties.data());
        for (uint32_t i = 0; i < layerPropertyCount; ++i)
        {
            const char* layerName = layerProperties[i].layerName;
            Log("Instance extensions for layer: %s\n", layerName);

            uint32_t propertyCount;
            vkEnumerateInstanceExtensionProperties(layerName, &propertyCount, nullptr);
            std::vector<VkExtensionProperties> extensions(propertyCount);
            vkEnumerateInstanceExtensionProperties(layerName, &propertyCount, extensions.data());

            for (uint32_t j = 0; j < propertyCount; ++j)
                Log("- %s#%d\n", extensions[j].extensionName, extensions[j].specVersion);
        }
    }
#endif

    uint32_t physicalDeviceCount = 0;

    vkEnumeratePhysicalDevices(vkInstance, &physicalDeviceCount, nullptr);
    assert(physicalDeviceCount);

    std::vector<VkPhysicalDevice> vkPhysicalDevices(physicalDeviceCount);
    vkEnumeratePhysicalDevices(vkInstance, &physicalDeviceCount, vkPhysicalDevices.data());

    VkPhysicalDevice vkRetPhysicalDevice = nullptr;

    for (std::vector<VkPhysicalDevice>::const_iterator iter = vkPhysicalDevices.begin(); iter != vkPhysicalDevices.end(); ++iter)
    {
        VkPhysicalDevice vkPhysicalDevice = *iter;

        VkPhysicalDeviceProperties deviceProperties;
        vkGetPhysicalDeviceProperties(vkPhysicalDevice, &deviceProperties);

        VkPhysicalDeviceFeatures deviceFeatures;
        vkGetPhysicalDeviceFeatures(vkPhysicalDevice, &deviceFeatures);

        #ifdef DEBUG_DUMP_DEVICE_EXTENSIONS
        // global device extensions (ie. not connected to a layer)
        Log("%s: Global physical device extensions:\n", deviceProperties.deviceName);

        uint32_t propertyCount;
        vkEnumerateDeviceExtensionProperties(vkPhysicalDevice, nullptr, &propertyCount, nullptr);
        std::vector<VkExtensionProperties> extensions(propertyCount);
        vkEnumerateDeviceExtensionProperties(vkPhysicalDevice, nullptr, &propertyCount, extensions.data());

        for (uint32_t j = 0; j < propertyCount; ++j)
            Log("- %s#%d\n", extensions[j].extensionName, extensions[j].specVersion);

        // vkEnumerateDeviceLayerProperties for given layer
        uint32_t layerPropertyCount;
        vkEnumerateDeviceLayerProperties(vkPhysicalDevice, &layerPropertyCount, nullptr);
        std::vector<VkLayerProperties> layerProperties(layerPropertyCount);
        vkEnumerateDeviceLayerProperties(vkPhysicalDevice, &layerPropertyCount, layerProperties.data());
        for (uint32_t i = 0; i < layerPropertyCount; ++i)
        {
            const char* layerName = layerProperties[i].layerName;
            Log("%s: Physical Device extensions for layer: %s\n", deviceProperties.deviceName, layerName);

            uint32_t propertyCount;
            vkEnumerateDeviceExtensionProperties(vkPhysicalDevice, layerName, &propertyCount, nullptr);
            std::vector<VkExtensionProperties> extensions(propertyCount);
            vkEnumerateDeviceExtensionProperties(vkPhysicalDevice, layerName, &propertyCount, extensions.data());

            for (uint32_t j = 0; j < propertyCount; ++j)
                Log("- %s#%d\n", extensions[j].extensionName, extensions[j].specVersion);
        }
        #endif

        PhysicalDevice::SwapChainSupport swapChainSupport(vkPhysicalDevice, vkSurface);

        switch(deviceProperties.deviceType)
        {
            case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:      // atm: windows
            case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:    // atm: android
                if (deviceFeatures.samplerAnisotropy &&
                    swapChainSupport.formats.size() &&
                    swapChainSupport.presentModes.size())
                {
                    vkRetPhysicalDevice = vkPhysicalDevice;
                }
                break;
            default:
                break;
        }
    }

    assertm(vkRetPhysicalDevice, "failed to find suitable physical device");
    return vkRetPhysicalDevice;
}

void PhysicalDevice::Properties::GatherFromDeviceQuery(VkPhysicalDevice vkPhysicalDevice)
{
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(vkPhysicalDevice, &properties);

    m_uniformBufferAlignment = properties.limits.minUniformBufferOffsetAlignment;

    VkPhysicalDeviceFeatures features;
    vkGetPhysicalDeviceFeatures(vkPhysicalDevice, &features);

    assert(features.samplerAnisotropy); // we could probably live without it, but i'll assert on it for now
    assert(features.shaderImageGatherExtended);
    m_support.m_shaderClipDistance = features.shaderClipDistance;
    m_support.m_textureCompressionBC = features.textureCompressionBC;
    m_support.fillModeNonSolid = features.fillModeNonSolid;
}

void PhysicalDevice::Properties::SetDeviceFeatures(VkPhysicalDeviceFeatures& features)
{
    features.samplerAnisotropy = VK_TRUE;
    features.shaderClipDistance = m_support.m_shaderClipDistance;
    features.textureCompressionBC = m_support.m_textureCompressionBC;
    features.fillModeNonSolid = m_support.fillModeNonSolid;
    features.shaderImageGatherExtended = VK_TRUE; // for TILED_LIGHTING currently
}
