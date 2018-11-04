#include "stdafx.h"
#include "PhysicalDevice.h"
#include "System/Log.h"

VkPhysicalDevice PhysicalDevice::Find(VkInstance vkInstance, VkSurfaceKHR vkSurface)
{
	uint32_t physicalDeviceCount = 0;

	vkEnumeratePhysicalDevices(vkInstance, &physicalDeviceCount, nullptr);
	assert(physicalDeviceCount);

	std::vector<VkPhysicalDevice> vkPhysicalDevices(physicalDeviceCount);
	vkEnumeratePhysicalDevices(vkInstance, &physicalDeviceCount, vkPhysicalDevices.data());

	for (std::vector<VkPhysicalDevice>::const_iterator iter = vkPhysicalDevices.begin(); iter != vkPhysicalDevices.end(); ++iter)
	{
		VkPhysicalDevice vkPhysicalDevice = *iter;

		VkPhysicalDeviceProperties deviceProperties;
		vkGetPhysicalDeviceProperties(vkPhysicalDevice, &deviceProperties);

		VkPhysicalDeviceFeatures deviceFeatures;
		vkGetPhysicalDeviceFeatures(vkPhysicalDevice, &deviceFeatures);

        #if 0
        // global device extensions (ie. not connected to a layer)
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
            Log("Layer: %s\n", layerName);

            uint32_t propertyCount;
            vkEnumerateDeviceExtensionProperties(vkPhysicalDevice, layerName, &propertyCount, nullptr);
            std::vector<VkExtensionProperties> extensions(propertyCount);
            vkEnumerateDeviceExtensionProperties(vkPhysicalDevice, layerName, &propertyCount, extensions.data());

            for (uint32_t j = 0; j < propertyCount; ++j)
                Log("- %s#%d\n", extensions[j].extensionName, extensions[j].specVersion);
        }
        #endif

		PhysicalDevice::SwapChainSupport swapChainSupport(vkPhysicalDevice, vkSurface);

		if (deviceProperties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU &&
			deviceFeatures.geometryShader &&
			deviceFeatures.samplerAnisotropy &&
			swapChainSupport.formats.size() &&
			swapChainSupport.presentModes.size())
		{
			return vkPhysicalDevice;
		}
	}

	return nullptr;
}

// properties: VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT (cpu) 
uint32_t PhysicalDevice::FindMemoryType(VkPhysicalDevice physicalDevice, uint32_t typeFilter, VkMemoryPropertyFlags properties)
{
	VkPhysicalDeviceMemoryProperties memProperties;
	vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memProperties);

	for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++)
	{
		if ((typeFilter & (1 << i)) &&
			(memProperties.memoryTypes[i].propertyFlags & properties) == properties)
		{
			return i;
		}
	}

	assert(false); // "failed to find suitable memory type!"
	return -1;
}
