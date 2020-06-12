#include "stdafx.h"
#include "Instance.h"
#include "ObjectRegistry.h"
#include "VulkanDebug.h"
#include "System/Log.h"

#if defined _WINDOWS
    #include <vulkan_win32.h>
    #define SURFACE_EXTENSION VK_KHR_WIN32_SURFACE_EXTENSION_NAME
#elif defined ANDROID
    #include <vulkan/vulkan_android.h>
    #include <vulkan/vulkan_core.h>
    #include <dlfcn.h>
    #define SURFACE_EXTENSION VK_KHR_ANDROID_SURFACE_EXTENSION_NAME
#else
    #error unknown platform
#endif

#ifdef USE_VOLK
    // vkEnumerateInstanceLayerProperties() seems to crash on android without volk
    #include "third_party/volk/volk.h"
#endif

#ifdef _DEBUG
    // it may still not be supported, but at least request it
    #define VULKAN_ALLOW_VALIDATION
#endif

const char* Instance::ValidationLayerName = "VK_LAYER_KHRONOS_validation";

Instance::Instance()
    : m_validationLayersEnabled(false)
{
#ifdef USE_VOLK
    // - just loading the layers doesn't seem to be sufficient on android,
    //   the loader does return non-null for vkGetInstanceProcAddr(vkCreateDebugUtilsMessengerEXT)
    //   but the function crashes
    // - there is discussion here, which suggests it should be ok now
    //   https://github.com/KhronosGroup/Vulkan-ValidationLayers/issues/1336
    // - however, i'm just going with what Vulkan-Samples does
    //   and pulling in volk to handle it.
    //   ultimately we should abstract this (or use volk consistently)
    volkInitialize();
#endif

    std::vector<const char*> requiredExtensions;
    std::vector<const char*> requiredLayers;

    // we can query
    // - extensions: vkEnumerateInstanceExtensionProperties()
    // - instances: vkEnumerateInstanceLayerProperties()
    // but instead i'm just going to insist on some

#if 0 // HACK: should remove this completely, the code is already in the validation check
    // debug only
    {
        uint32_t extensionCount = 0;
        vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount, nullptr);

        std::vector<VkExtensionProperties> extensions(extensionCount);
        vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount, extensions.data());

        extensionCount = extensionCount;
    }
#endif

    requiredExtensions.push_back(VK_KHR_SURFACE_EXTENSION_NAME);
    requiredExtensions.push_back(SURFACE_EXTENSION);

#ifdef VULKAN_ALLOW_VALIDATION
    if (SupportsValidationLayers())
    {
        VulkanDebug::InstanceProbe(requiredExtensions);

        requiredLayers.push_back(ValidationLayerName);
        m_validationLayersEnabled = true;
    }
#endif

    VkApplicationInfo appInfo = {};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "Hello Triangle";
    appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.pEngineName = "mappyEngine";
    appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.apiVersion = VK_API_VERSION_1_0;

    VkInstanceCreateInfo createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &appInfo;
    createInfo.enabledExtensionCount = (uint32_t)requiredExtensions.size();
    createInfo.ppEnabledExtensionNames = requiredExtensions.data();
    createInfo.enabledLayerCount = (uint32_t)requiredLayers.size();
    createInfo.ppEnabledLayerNames = requiredLayers.data();

    VK_CHECK(vkCreateInstance(&createInfo, nullptr, &m_vkInstance));

#ifdef USE_VOLK
    volkLoadInstance(m_vkInstance);
#endif

    VulkanDebug::InstanceInit(m_vkInstance);
}

Instance::~Instance()
{
    VulkanDebug::InstanceDone(m_vkInstance);

    vkDestroyInstance(m_vkInstance, nullptr);
}

bool Instance::SupportsValidationLayers() const
{
    uint32_t numLayers;
    vkEnumerateInstanceLayerProperties(&numLayers, nullptr);

    std::vector<VkLayerProperties> availableLayers(numLayers);
    vkEnumerateInstanceLayerProperties(&numLayers, availableLayers.data());

    bool found = false;

    for (std::vector<VkLayerProperties>::const_iterator iter = availableLayers.begin(); iter != availableLayers.end(); ++iter)
    {
        #if 1
        Log("Layer: %s\n", iter->layerName);
        const char* layerName = iter->layerName; // passing 'nullptr' instead gets global ones

        uint32_t numExtensionProperties;
        vkEnumerateInstanceExtensionProperties(iter->layerName, &numExtensionProperties, nullptr);

        std::vector<VkExtensionProperties> availableExtensionProperties(numExtensionProperties);
        vkEnumerateInstanceExtensionProperties(iter->layerName, &numExtensionProperties, availableExtensionProperties.data());

        for (uint32_t i = 0; i < numExtensionProperties; ++i)
            Log("- %s#%d\n", availableExtensionProperties[i].extensionName, availableExtensionProperties[i].specVersion);
        #endif

        if (!strcmp(iter->layerName, ValidationLayerName))
            found = true;
    }

    return found;
}
