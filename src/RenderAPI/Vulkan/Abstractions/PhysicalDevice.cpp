#include "stdafx.h"
#include "PhysicalDevice.h"
#include "SwapChainSupport.h"
#include "System/Log.h"

#define DEBUG_DUMP_INSTANCE_EXTENSIONS
#define DEBUG_DUMP_DEVICE_EXTENSIONS

//#define DEBUG_HACK_DISABLE_SHADER_CLIP_DISTANCE // as per my phone

void PhysicalDevice::GatherLayerProperties(VkPhysicalDevice vkPhysicalDevice, std::vector<VkLayerProperties>& layerProperties)
{
    uint32_t layerPropertyCount;
    vkEnumerateDeviceLayerProperties(vkPhysicalDevice, &layerPropertyCount, nullptr);

    layerProperties.resize(layerPropertyCount);
    vkEnumerateDeviceLayerProperties(vkPhysicalDevice, &layerPropertyCount, layerProperties.data());
}

void PhysicalDevice::GatherExtensionProperties(VkPhysicalDevice vkPhysicalDevice, const char* layerNameOrNull, std::vector<VkExtensionProperties>& extensionProperties)
{
    uint32_t propertyCount;
    vkEnumerateDeviceExtensionProperties(vkPhysicalDevice, nullptr, &propertyCount, nullptr);

    extensionProperties.resize(propertyCount);
    vkEnumerateDeviceExtensionProperties(vkPhysicalDevice, nullptr, &propertyCount, extensionProperties.data());
}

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
        Log("Found %d instance layers\n", layerPropertyCount);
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

    Log("Enumerating physical devices\n");
    for (std::vector<VkPhysicalDevice>::const_iterator iter = vkPhysicalDevices.begin(); iter != vkPhysicalDevices.end(); ++iter)
    {
        VkPhysicalDevice vkPhysicalDevice = *iter;

        VkPhysicalDeviceProperties deviceProperties;
        vkGetPhysicalDeviceProperties(vkPhysicalDevice, &deviceProperties);

        VkPhysicalDeviceFeatures deviceFeatures;
        vkGetPhysicalDeviceFeatures(vkPhysicalDevice, &deviceFeatures);

        Log("%s: device (deviceType=%d):\n", deviceProperties.deviceName, deviceProperties.deviceType);

        #ifdef DEBUG_DUMP_DEVICE_EXTENSIONS
        // global device extensions (ie. not connected to a layer)
        Log("- Global physical device extensions:\n");

        std::vector<VkExtensionProperties> extensions;
        GatherExtensionProperties(vkPhysicalDevice, nullptr, extensions);

        for (const VkExtensionProperties& extension : extensions)
            Log("-- %s#%d\n", extension.extensionName, extension.specVersion);

        // vkEnumerateDeviceLayerProperties for given layer
        std::vector<VkLayerProperties> layerProperties;
        GatherLayerProperties(vkPhysicalDevice, layerProperties);
        Log("Found %d device layers\n", layerProperties.size());
        for (const VkLayerProperties& properties : layerProperties)
        {
            const char* layerName = properties.layerName;
            Log("- Physical Device extensions for layer: %s\n", layerName);

            GatherExtensionProperties(vkPhysicalDevice, layerName, extensions);

            for (const VkExtensionProperties& extension : extensions)
                Log("-- %s#%d\n", extension.extensionName, extension.specVersion);
        }
        #endif

        SwapChainSupport swapChainSupport(vkPhysicalDevice, vkSurface);

        switch(deviceProperties.deviceType)
        {
            case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:      // atm: windows
            case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:    // atm: android
            case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:       // android virtual device
                Log("- valid deviceType, checking valid formats and present modes\n");
                if (swapChainSupport.ValidFormatsAndPresentModes())
                {
                    vkRetPhysicalDevice = vkPhysicalDevice;
                }
                break;
            default:
                Log("- skipping deviceType\n");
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
    m_maxBoundDescriptorSets = properties.limits.maxBoundDescriptorSets;

    VkPhysicalDeviceFeatures features;
    vkGetPhysicalDeviceFeatures(vkPhysicalDevice, &features);

    m_support.m_samplerAnisotropy = features.samplerAnisotropy;
#ifdef DEBUG_HACK_DISABLE_SHADER_CLIP_DISTANCE
    m_support.m_shaderClipDistance = VK_FALSE;
#else
    m_support.m_shaderClipDistance = features.shaderClipDistance;
#endif
    m_support.m_textureCompressionBC = features.textureCompressionBC;
    m_support.fillModeNonSolid = features.fillModeNonSolid;
    assert(features.shaderImageGatherExtended);
}

void PhysicalDevice::Properties::SetDeviceFeatures(VkPhysicalDeviceFeatures& features)
{
    features.samplerAnisotropy = m_support.m_samplerAnisotropy;
    features.shaderClipDistance = m_support.m_shaderClipDistance;
    features.textureCompressionBC = m_support.m_textureCompressionBC;
    features.fillModeNonSolid = m_support.fillModeNonSolid;
    features.shaderImageGatherExtended = VK_TRUE; // for TILED_LIGHTING currently
}
