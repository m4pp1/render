#include "stdafx.h"
#include "PhysicalDevice.h"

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
