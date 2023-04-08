#include "stdafx.h"
#include "LogicalDevice.h"
#include "WindowSurface.h"
#include "Instance.h"
#include "PhysicalDevice.h"
#include "ObjectRegistry.h"
#include "VulkanDebug.h"
#include "System/Log.h"

#ifdef VK_KHR_SHADER_NON_SEMANTIC_INFO_EXTENSION_NAME
    #define SDK_HAS_NON_SEMANTIC_DEBUG
#endif

#ifdef VK_KHR_MAINTENANCE_4_EXTENSION_NAME
    #define SDK_HAS_MAINTENANCE_4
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
            {
                m_graphicsAndPresentFamily = index;
                m_timestampValidBits = queueFamily.timestampValidBits;
            }
        }
    }

    uint32_t m_graphicsAndPresentFamily;
    uint32_t m_timestampValidBits;
};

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
    m_enabledExtensions = 0;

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

        // query device extensions (nb. doesn't check global ones)
        std::vector<VkLayerProperties> availableLayers;
        PhysicalDevice::GatherLayerProperties(vkPhysicalDevice, availableLayers);
        for (const VkLayerProperties& properties : availableLayers)
        {
            std::vector<VkExtensionProperties> layerExtensions;
            PhysicalDevice::GatherExtensionProperties(vkPhysicalDevice, properties.layerName, layerExtensions);

            for (const VkExtensionProperties& extension : layerExtensions)
            {
                #ifdef SDK_HAS_NON_SEMANTIC_DEBUG
                if (!strcmp(extension.extensionName, VK_KHR_SHADER_NON_SEMANTIC_INFO_EXTENSION_NAME))
                    m_enabledExtensions |= EnabledExtensions_ShaderNonSemanticInfo;
                #endif

                #ifdef SDK_HAS_MAINTENANCE_4
                if (!strcmp(extension.extensionName, VK_KHR_MAINTENANCE_4_EXTENSION_NAME))
                    m_enabledExtensions |= EnabledExtensions_Maintenence4;
                #endif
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
            #ifdef ANDROID
            // On Android (only) adding validation as a device layer (matching what we do for instance layers)
            // generates "Device layers disagree with instance layers and are overridden by instance layers".
            // The following suggests device layers are deprecated
            // https://stackoverflow.com/questions/47635276/device-validation-layer-vulkan
            // For now, keeping this as an Android only fix
            #else
            requiredLayers.push_back(VulkanDebug::ValidationLayerName);
            #endif

            #if 0 // my mediapad m5 doesn't support this :(
            //requiredExtensions.push_back(VK_KHR_RELAXED_BLOCK_LAYOUT_EXTENSION_NAME); // allow weird layouts, eg. "float then float3"
            #endif

            VulkanDebug::DeviceProbe(vkPhysicalDevice, requiredExtensions); // this is a *device* extension
        }
        #if 0 // shouldn't be specified if using VK_API_VERSION_1_1 (UNASSIGNED-BestPractices-vkCreateDevice-deprecated-extension)
        requiredExtensions.push_back(VK_KHR_MAINTENANCE1_EXTENSION_NAME); // allow negative heights in viewport to avoid position negate and 1-v
        requiredExtensions.push_back(VK_KHR_MAINTENANCE2_EXTENSION_NAME); // support VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_STENCIL_ATTACHMENT_OPTIMAL_KHR, see https://www.reddit.com/r/vulkan/comments/7k64qi/image_layout_for_readonly_depth_and_writable/
        #endif

        #ifdef SDK_HAS_NON_SEMANTIC_DEBUG
        if (m_enabledExtensions & EnabledExtensions_ShaderNonSemanticInfo)
            requiredExtensions.push_back(VK_KHR_SHADER_NON_SEMANTIC_INFO_EXTENSION_NAME); // required for spvOptions.emitNonSemanticShaderDebugInfo, will handle later
        #endif

        #ifdef SDK_HAS_MAINTENANCE_4
        if (m_enabledExtensions & EnabledExtensions_Maintenence4)
            requiredExtensions.push_back(VK_KHR_MAINTENANCE_4_EXTENSION_NAME);
        #endif

        //requiredExtensions.push_back(VK_KHR_MAINTENANCE_4_EXTENSION_NAME); // shim for "vertex shader writes to output location 2.0 which is not consumed by fragment shader"

        VkDeviceCreateInfo deviceCreateInfo = {};
        deviceCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        deviceCreateInfo.pQueueCreateInfos = &queueCreateInfo;
        deviceCreateInfo.queueCreateInfoCount = 1;
        deviceCreateInfo.pEnabledFeatures = &deviceFeatures;
        deviceCreateInfo.enabledLayerCount = (uint32_t)requiredLayers.size();
        deviceCreateInfo.ppEnabledLayerNames = requiredLayers.data();
        deviceCreateInfo.enabledExtensionCount = (uint32_t)requiredExtensions.size();
        deviceCreateInfo.ppEnabledExtensionNames = requiredExtensions.data();

        #ifdef SDK_HAS_MAINTENANCE_4
        // re physicalDeviceFeatures2.features:
        //   Vulkan 1.1 allows you to set additional flags, but you must do it via a VkPhysicalDeviceFeatures2
        //   which bizarrely also includes an alternate way to set 'features', so null out the old ones
        VkPhysicalDeviceFeatures2 physicalDeviceFeatures2 = {};
        VkPhysicalDeviceMaintenance4FeaturesKHR physicalDeviceMaintenance4Features = {};

        if (m_enabledExtensions & EnabledExtensions_Maintenence4)
        {
            physicalDeviceFeatures2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
            physicalDeviceFeatures2.features = deviceFeatures;
            deviceCreateInfo.pEnabledFeatures = nullptr; // don't set features in two places, see note above
            deviceCreateInfo.pNext = &physicalDeviceFeatures2;

            physicalDeviceMaintenance4Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_4_FEATURES_KHR;
            physicalDeviceMaintenance4Features.maintenance4 = VK_TRUE;
            physicalDeviceFeatures2.pNext = &physicalDeviceMaintenance4Features;
        }
        #endif

        VK_CHECK(vkCreateDevice(vkPhysicalDevice, &deviceCreateInfo, nullptr, &m_vkDevice));

        // fetch the queue, while we still have queueFamilyIndices
        m_graphicsAndPresentQueueIndex = queueFamilyIndices.m_graphicsAndPresentFamily;

        m_vkQueue = nullptr;
        vkGetDeviceQueue(m_vkDevice, queueFamilyIndices.m_graphicsAndPresentFamily, 0, &m_vkQueue);
        assert(m_vkQueue);

        m_timestampValidBits = queueFamilyIndices.m_timestampValidBits;
    }

    m_graphicsAndPresentQueue.Init(m_vkQueue);

    VulkanDebug::DeviceInit(m_vkDevice);

    m_allocator.Init(m_vkPhysicalDevice, m_vkDevice);
}

void LogicalDevice::Done()
{
    // really we should destroy the queue before the device, fortunately queue doesn't require destruction
    vkDestroyDevice(m_vkDevice, nullptr);
    ObjectRegistry::Destroyed(VK_OBJECT_TYPE_DEVICE, (uint64_t)m_vkDevice);  // this hook seems to be missing

    m_allocator.Done();
}
