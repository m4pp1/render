#include "stdafx.h"
#include "LogicalDevice.h"
#include "WindowSurface.h"
#include "Instance.h"
#include "PhysicalDevice.h"
#include "ObjectRegistry.h"
#include "System/Log.h"

#ifdef USE_VOLK
    #include "third_party/volk/volk.h"
#endif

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

//
// LogicalDevice
//

LogicalDevice::LogicalDevice()
    : m_vkPhysicalDevice(nullptr)
    , m_vkDevice(nullptr)
    , m_graphicsAndPresentQueue(nullptr)
{
}

void LogicalDevice::Init(VkPhysicalDevice vkPhysicalDevice, WindowSurface* windowSurface, const SRGBFlags& srgbFlags, const bool enableValidationLayers)
{
    m_srgbFlags = srgbFlags;
    m_properties.GatherFromDeviceQuery(vkPhysicalDevice);

    m_vkPhysicalDevice = vkPhysicalDevice;
    m_vkDevice = CreateLogicalDevice(vkPhysicalDevice, windowSurface, enableValidationLayers); // nb. this *writes* m_vkQueue
    m_graphicsAndPresentQueue.Init(m_vkQueue);

    m_debugUtilsSetObjectNameFunc = (PFN_vkSetDebugUtilsObjectNameEXT) vkGetDeviceProcAddr(m_vkDevice, "vkSetDebugUtilsObjectNameEXT");
    if (m_debugUtilsSetObjectNameFunc == nullptr)
    {
        #ifdef USE_VOLK
        // beware: under android this will only resolve when running in RenderDoc etc (not from a normal debugger launch)
        m_debugMarkerSetObjectNameFunc = vkDebugMarkerSetObjectNameEXT;
        #else
        m_debugMarkerSetObjectNameFunc = (PFN_vkDebugMarkerSetObjectNameEXT)vkGetDeviceProcAddr(m_vkDevice, "vkDebugMarkerSetObjectNameEXT");
        #endif
    }
    else
        m_debugMarkerSetObjectNameFunc = nullptr;

    m_allocator.Init(m_vkPhysicalDevice, m_vkDevice);
}

void LogicalDevice::Done()
{
    // really we should destroy the queue before the device, fortunately queue doesn't require destruction
    vkDestroyDevice(m_vkDevice, nullptr);
    ObjectRegistry::Destroyed(VK_OBJECT_TYPE_DEVICE, (uint64_t)m_vkDevice);  // this hook seems to be missing

    m_allocator.Done();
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
    m_properties.SetDeviceFeatures(deviceFeatures);

    //
    bool hasDebugMakers = false;

    Log("Device extensions");
    uint32_t extCount = 0;
    vkEnumerateDeviceExtensionProperties(vkPhysicalDevice, nullptr, &extCount, nullptr);
    if (extCount > 0)
    {
        std::vector<VkExtensionProperties> extensions(extCount);
        if (vkEnumerateDeviceExtensionProperties(vkPhysicalDevice, nullptr, &extCount, &extensions.front()) == VK_SUCCESS)
        {
            for (auto ext : extensions)
            {
                Log("- %s", ext.extensionName);

                if (!strcmp(ext.extensionName, "VK_EXT_DEBUG_MARKER_EXTENSION_NAME"))
                    hasDebugMakers = true;
            }
        }
    }

    // note: this duplicates the layer setup in InitInstance()
    // we could share the struct instead?
    // i've not bothered setting the extensions either and it doesn't seem to mind?!
    std::vector<const char*> requiredLayers;
    std::vector<const char*> requiredExtensions;
    requiredExtensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    if (enableValidationLayers)
    {
        requiredLayers.push_back(Instance::ValidationLayerName);
        requiredExtensions.push_back(VK_KHR_RELAXED_BLOCK_LAYOUT_EXTENSION_NAME); // allow weird layouts, eg. "float then float3"

        if (hasDebugMakers)
            requiredExtensions.push_back(VK_EXT_DEBUG_MARKER_EXTENSION_NAME); // this is a *device* extension
    }
    requiredExtensions.push_back(VK_KHR_MAINTENANCE1_EXTENSION_NAME); // allow negative heights in viewport to avoid position negate and 1-v
    requiredExtensions.push_back(VK_KHR_MAINTENANCE2_EXTENSION_NAME); // support VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_STENCIL_ATTACHMENT_OPTIMAL_KHR, see https://www.reddit.com/r/vulkan/comments/7k64qi/image_layout_for_readonly_depth_and_writable/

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

void LogicalDevice::SetObjectName(VkObjectType objectType, uint64_t object, const char* name)
{
    if (m_debugUtilsSetObjectNameFunc)
    {
        VkDebugUtilsObjectNameInfoEXT marker = { VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT };
        marker.objectType = objectType;
        marker.objectHandle = object;
        marker.pObjectName = name;
        m_debugUtilsSetObjectNameFunc(m_vkDevice, &marker);
    }
    else if (m_debugMarkerSetObjectNameFunc)
    {
        VkDebugMarkerObjectNameInfoEXT marker = { };
        marker.objectType = (VkDebugReportObjectTypeEXT)objectType; // these map alarmingly well
        marker.object = object;
        marker.pObjectName = name;
        m_debugMarkerSetObjectNameFunc(m_vkDevice, &marker);
    }

    gObjectName[objectType][object] = name;
}
