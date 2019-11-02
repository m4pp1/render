#include "stdafx.h"
#include "LogicalDevice.h"
#include "WindowSurface.h"
#include "Instance.h"
#include "PhysicalDevice.h"
#include "ObjectRegistry.h"

//
// QueueFamilies
// note: 
// - this is a bit sloppy, vulkan-tutorial.com does additional work, purporting to support separate 
//   indices for graphics and present, but then gives up at the last minute.
//   i'm giving up earlier, as what's the point :P
//

struct QueueFamilyIndices
{
    QueueFamilyIndices(VkPhysicalDevice vkPhysicalDevice, VkSurfaceKHR surface)
        : m_graphicsAndPresentFamily(-1)
    {
        uint32_t queueFamilyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(vkPhysicalDevice, &queueFamilyCount, nullptr);

        std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
        vkGetPhysicalDeviceQueueFamilyProperties(vkPhysicalDevice, &queueFamilyCount, queueFamilies.data());

        int index = 0;
        for (std::vector<VkQueueFamilyProperties>::const_iterator iter = queueFamilies.begin(); iter != queueFamilies.end(); ++iter, ++index)
        {
            VkQueueFamilyProperties queueFamily = *iter;

            VkBool32 presentSupport = false;
            vkGetPhysicalDeviceSurfaceSupportKHR(vkPhysicalDevice, index, surface, &presentSupport);

            bool validQueueForGraphicsFamily = (queueFamily.queueCount && queueFamily.queueFlags & VK_QUEUE_GRAPHICS_BIT);
            bool validQueueForPresentFamily = (presentSupport != 0);

            if (validQueueForGraphicsFamily && validQueueForPresentFamily)
                m_graphicsAndPresentFamily = index;
        }
    }

    uint32_t m_graphicsAndPresentFamily;
};

// TODO: this should be debug only, and used by debug reporting in Instance
// for now this is in a global as it's easier to get from the watch window
typedef std::map<uint64_t, std::string> ObjectHandleToName;
ObjectHandleToName gObjectName[VK_DEBUG_REPORT_OBJECT_TYPE_END_RANGE_EXT + 1];

LogicalDevice::LogicalDevice()
    : m_vkPhysicalDevice(nullptr)
    , m_vkDevice(nullptr)
    , m_graphicsAndPresentQueue(nullptr)
{
}

void LogicalDevice::Init(VkPhysicalDevice vkPhysicalDevice, WindowSurface* windowSurface, const bool enableValidationLayers)
{
    m_vkPhysicalDevice = vkPhysicalDevice;
    m_vkDevice = CreateLogicalDevice(vkPhysicalDevice, windowSurface, enableValidationLayers); // nb. this *writes* m_vkQueue
    m_graphicsAndPresentQueue.Init(m_vkQueue);

    m_setObjectNameFunc = (PFN_vkDebugMarkerSetObjectNameEXT)vkGetDeviceProcAddr(m_vkDevice, "vkDebugMarkerSetObjectNameEXT");

    VkPhysicalDeviceProperties physicalProperties;
    vkGetPhysicalDeviceProperties(m_vkPhysicalDevice, &physicalProperties);
    m_uniformBufferAlignment = physicalProperties.limits.minUniformBufferOffsetAlignment;
}

void LogicalDevice::Done()
{
    // really we should destroy the queue before the device, fortunately queue doesn't require destruction
    vkDestroyDevice(m_vkDevice, nullptr);
    ObjectRegistry::Destroyed(VK_OBJECT_TYPE_DEVICE, (uint64_t)m_vkDevice);  // this hook seems to be missing
}

VkDevice LogicalDevice::CreateLogicalDevice(VkPhysicalDevice vkPhysicalDevice, WindowSurface* windowSurface, const bool enableValidationLayers)
{
    QueueFamilyIndices queueFamilyIndices(vkPhysicalDevice, windowSurface->Get());

    VkDeviceQueueCreateInfo queueCreateInfo = {};
    queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueCreateInfo.queueFamilyIndex = queueFamilyIndices.m_graphicsAndPresentFamily;
    queueCreateInfo.queueCount = 1;

    float queuePriority = 1.0f;
    queueCreateInfo.pQueuePriorities = &queuePriority;

    VkPhysicalDeviceFeatures deviceFeatures = {};
    deviceFeatures.samplerAnisotropy = VK_TRUE;
    deviceFeatures.shaderClipDistance = VK_TRUE; // for Landscape
    deviceFeatures.textureCompressionBC = VK_TRUE; // for Alex
    deviceFeatures.fillModeNonSolid = VK_TRUE; // for debug
    deviceFeatures.shaderImageGatherExtended = VK_TRUE; // for TILED_LIGHTING currently

    // note: this duplicates the layer setup in InitInstance()
    // we could share the struct instead?
    // i've not bothered setting the extensions either and it doesn't seem to mind?!
    std::vector<const char*> requiredLayers;
    std::vector<const char*> requiredExtensions;
    requiredExtensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    if (enableValidationLayers)
    {
        requiredLayers.push_back(Instance::ValidationLayerName);
        requiredExtensions.push_back(VK_EXT_DEBUG_MARKER_EXTENSION_NAME); // specify VK_EXT_DEBUG_REPORT_EXTENSION_NAME on your Instance or this won't work
        requiredExtensions.push_back(VK_KHR_RELAXED_BLOCK_LAYOUT_EXTENSION_NAME); // allow weird layouts, eg. "float then float3"
        requiredExtensions.push_back(VK_KHR_MAINTENANCE1_EXTENSION_NAME); // allow negative heights in viewport to avoid position negate and 1-v
        requiredExtensions.push_back(VK_KHR_MAINTENANCE2_EXTENSION_NAME); // support VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_STENCIL_ATTACHMENT_OPTIMAL_KHR, see https://www.reddit.com/r/vulkan/comments/7k64qi/image_layout_for_readonly_depth_and_writable/
    }

    VkDeviceCreateInfo deviceCreateInfo = {};
    deviceCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    deviceCreateInfo.pQueueCreateInfos = &queueCreateInfo;
    deviceCreateInfo.queueCreateInfoCount = 1;
    deviceCreateInfo.pEnabledFeatures = &deviceFeatures;
    deviceCreateInfo.enabledLayerCount = (uint32_t)requiredLayers.size();
    deviceCreateInfo.ppEnabledLayerNames = requiredLayers.data();
    deviceCreateInfo.enabledExtensionCount = (uint32_t)requiredExtensions.size();
    deviceCreateInfo.ppEnabledExtensionNames = requiredExtensions.data();

    VkDevice vkLogicalDevice;
    VK_CHECK(vkCreateDevice(vkPhysicalDevice, &deviceCreateInfo, nullptr, &vkLogicalDevice));

    // fetch the queue, while we still have queueFamilyIndices
    m_graphicsAndPresentQueueIndex = queueFamilyIndices.m_graphicsAndPresentFamily;

    m_vkQueue = nullptr;
    vkGetDeviceQueue(vkLogicalDevice, queueFamilyIndices.m_graphicsAndPresentFamily, 0, &m_vkQueue);
    assert(m_vkQueue);

    return vkLogicalDevice;
}

VkDeviceMemory LogicalDevice::Alloc(const VkMemoryRequirements& memRequirements, VkMemoryPropertyFlags properties)
{
    VkMemoryAllocateInfo allocInfo = {};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = PhysicalDevice::FindMemoryType(m_vkPhysicalDevice, memRequirements.memoryTypeBits, properties);

    VkDeviceMemory memory;
    VK_CHECK(vkAllocateMemory(m_vkDevice, &allocInfo, nullptr, &memory));

    return memory;
}

void LogicalDevice::SetObjectName(VkDebugReportObjectTypeEXT objectType, uint64_t object, const char* name)
{
    VkDebugMarkerObjectNameInfoEXT marker = { VK_STRUCTURE_TYPE_DEBUG_MARKER_OBJECT_NAME_INFO_EXT };
    marker.objectType = objectType;
    marker.object = object;
    marker.pObjectName = name;
    m_setObjectNameFunc(m_vkDevice, &marker);

    gObjectName[objectType][object] = name;
}