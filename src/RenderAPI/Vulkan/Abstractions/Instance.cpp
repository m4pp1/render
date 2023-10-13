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

#ifdef _DEBUG
    // it may still not be supported, but at least request it
    #define VULKAN_ALLOW_VALIDATION // turn this off under nsight, afaics it's doing crazy jiggery-pokery to api calls
#endif

Instance::Instance()
    : m_vkInstance(nullptr)
    , m_validationLayersEnabled(false)
{
}

void Instance::Init()
{
    std::vector<const char*> requiredExtensions; // *instance* extensions
    std::vector<const char*> requiredLayers;

    requiredExtensions.push_back(VK_KHR_SURFACE_EXTENSION_NAME);
    requiredExtensions.push_back(SURFACE_EXTENSION);

    VulkanDebug::Init();

#ifdef VULKAN_ALLOW_VALIDATION
    std::vector<VkValidationFeatureEnableEXT> enabledFeatures;
    enabledFeatures.push_back(VK_VALIDATION_FEATURE_ENABLE_BEST_PRACTICES_EXT);
    //enabledFeatures.push_back(VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT); << not defined under android, and i don't need it yet - so removing

    VkValidationFeaturesEXT validationFeatures = {};
    validationFeatures.sType = VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT;
    validationFeatures.enabledValidationFeatureCount = enabledFeatures.size();
    validationFeatures.pEnabledValidationFeatures = enabledFeatures.data();

    if (VulkanDebug::SupportsValidationLayers())
    {
        VulkanDebug::InstanceProbe(requiredExtensions);

        requiredLayers.push_back(VulkanDebug::ValidationLayerName);
        m_validationLayersEnabled = true;
    }
#endif

    VkApplicationInfo appInfo = {};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "Hello Triangle";
    appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.pEngineName = "mappyEngine";
    appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    // - inside vkCreateInstance() it copies the VkInstanceCreateInfo, pointing pNext to something causing crashes
    //   repros in 1.3.231.1 and 1.3.236 on windows.
    // - bumping to 1.1 works around the issue, 
    //   see callum's post here https://vulkan-tutorial.com/Drawing_a_triangle/Setup/Logical_device_and_queues
    appInfo.apiVersion = VK_API_VERSION_1_1;

    VkInstanceCreateInfo createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &appInfo;
    createInfo.enabledExtensionCount = (uint32_t)requiredExtensions.size();
    createInfo.ppEnabledExtensionNames = requiredExtensions.data();
    createInfo.enabledLayerCount = (uint32_t)requiredLayers.size();
    createInfo.ppEnabledLayerNames = requiredLayers.data();

#ifdef VULKAN_ALLOW_VALIDATION
    if (m_validationLayersEnabled && validationFeatures.enabledValidationFeatureCount)
        createInfo.pNext = &validationFeatures;
#endif

    VK_CHECK(vkCreateInstance(&createInfo, nullptr, &m_vkInstance));

    VulkanDebug::InstanceInit(m_vkInstance);
}

Instance::~Instance()
{
    VulkanDebug::InstanceDone(m_vkInstance);

    vkDestroyInstance(m_vkInstance, nullptr);
}

void Instance::GatherLayerProperties(std::vector<VkLayerProperties>& layerProperties)
{
    uint32_t numLayers = 0;
    vkEnumerateInstanceLayerProperties(&numLayers, nullptr);

    layerProperties.resize(numLayers);
    vkEnumerateInstanceLayerProperties(&numLayers, layerProperties.data());
}

void Instance::GatherExtensionProperties(const char* layerNameOrNull, std::vector<VkExtensionProperties>& extensionProperties)
{
    uint32_t numExtensionProperties;
    vkEnumerateInstanceExtensionProperties(layerNameOrNull, &numExtensionProperties, nullptr);

    extensionProperties.resize(numExtensionProperties);
    vkEnumerateInstanceExtensionProperties(layerNameOrNull, &numExtensionProperties, extensionProperties.data());
}

void Instance::GatherAllLayersExtensionProperties(std::vector<VkExtensionProperties>& extensionProperties)
{
    std::vector<VkLayerProperties> availableLayers;
    GatherLayerProperties(availableLayers);

    for (const VkLayerProperties& layer : availableLayers)
    {
        std::vector<VkExtensionProperties> layerExtensionProperties;
        GatherExtensionProperties(layer.layerName, extensionProperties);

        for (const VkExtensionProperties& extension : layerExtensionProperties)
            extensionProperties.push_back(extension);
    }
}
