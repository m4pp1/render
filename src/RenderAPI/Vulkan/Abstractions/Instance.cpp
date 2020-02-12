#include "stdafx.h"
#include "Instance.h"
#include "ObjectRegistry.h"
#include "System/Log.h"

#ifdef _DEBUG
    // it may still not be supported, but at least request it
    #define VULKAN_ALLOW_VALIDATION
#endif

const char* Instance::ValidationLayerName = "VK_LAYER_LUNARG_standard_validation";

Instance::Instance()
    : m_validationLayersEnabled(false)
{
    std::vector<const char*> requiredExtensions;
    std::vector<const char*> requiredLayers;

    // we can query
    // - extensions: vkEnumerateInstanceExtensionProperties()
    // - instances: vkEnumerateInstanceLayerProperties()
    // but instead i'm just going to insist on some

    // debug only
    {
        uint32_t extensionCount = 0;
        vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount, nullptr);

        std::vector<VkExtensionProperties> extensions(extensionCount);
        vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount, extensions.data());
    }

    requiredExtensions.push_back(VK_KHR_SURFACE_EXTENSION_NAME);
    requiredExtensions.push_back(VK_KHR_WIN32_SURFACE_EXTENSION_NAME);

#ifdef VULKAN_ALLOW_VALIDATION
    if (SupportsValidationLayers())
    {
        requiredExtensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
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

    InitDebugCallback();
}

Instance::~Instance()
{
    DoneDebugCallback();

    vkDestroyInstance(m_vkInstance, nullptr);
}

bool Instance::SupportsValidationLayers()
{
    uint32_t numLayers;
    vkEnumerateInstanceLayerProperties(&numLayers, nullptr);

    std::vector<VkLayerProperties> availableLayers(numLayers);
    vkEnumerateInstanceLayerProperties(&numLayers, availableLayers.data());

    bool found = false;

    for (std::vector<VkLayerProperties>::const_iterator iter = availableLayers.begin(); iter != availableLayers.end(); ++iter)
    {
        #if 0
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

void Instance::InitDebugCallback()
{
    if (m_validationLayersEnabled)
    {
        VkDebugUtilsMessengerCreateInfoEXT createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
        createInfo.messageSeverity =
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        createInfo.messageType =
            VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        createInfo.pfnUserCallback = StaticDebugCallback;
        createInfo.pUserData = this;

        PFN_vkCreateDebugUtilsMessengerEXT func = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(
            m_vkInstance,
            "vkCreateDebugUtilsMessengerEXT");
        assert(func);
        VkResult result = func(m_vkInstance, &createInfo, nullptr, &m_vkCallback);
        assert(result == VK_SUCCESS);
    }
}

void Instance::DoneDebugCallback()
{
    if (m_validationLayersEnabled)
    {
        PFN_vkDestroyDebugUtilsMessengerEXT func = (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(
            m_vkInstance,
            "vkDestroyDebugUtilsMessengerEXT");
        assert(func);
        func(m_vkInstance, m_vkCallback, nullptr);
    }
}

VKAPI_ATTR VkBool32 VKAPI_CALL Instance::DebugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
    VkDebugUtilsMessageTypeFlagsEXT messageType,
    const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
    void* pUserData)
{
    const char* text = pCallbackData->pMessage;

    if (messageSeverity & (VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT))
    {
        Log("%s\n", pCallbackData->pMessage);
        for (size_t i = 0; i < pCallbackData->objectCount; ++i)
        {
            const VkDebugUtilsObjectNameInfoEXT* ext = &pCallbackData->pObjects[i];
            Log("0x%x: %s\n", ext->objectHandle, ext->pObjectName);
        }
        /* parse fails
        int image;
        if (sscanf_s(pCallbackData->pMessage, "image 0x%x", &image) == 1)
        {
        extern std::map<uint64_t, std::string> gObjectName[VK_DEBUG_REPORT_OBJECT_TYPE_END_RANGE_EXT + 1];
        Log("0x%x: %s\n", image, gObjectName[VK_DEBUG_REPORT_OBJECT_TYPE_IMAGE_EXT][image].c_str());
        }*/
    }

    if (messageSeverity == VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT)
    {
#if 1
        // horrible hack, vulkan is multiply calling my callback
        // i can see we're in debug_data.debug_callback_list twice, but idk why
        // i've just spent about 4 hours trying to build validation and can't face any more
        static char lastMessage[512] = { 0 };
        if (lastMessage[0])
            if (!strcmp(lastMessage, text))
                return VK_FALSE;
        strcpy_s(lastMessage, text);
#endif

        // OBJ ERROR is fine, but create/destroy notifies have been removed in the latest validation layers
        // really the only way to manage this is to wrapper all create/destroy calls. than can wait :P
        //Log("INFO: %s\n", text);

        char objType[1024];
        uint64_t globalId, objId;
        if (sscanf_s(text, "OBJ[0x%llx] : CREATE %s object 0x%llx", &globalId, objType, (unsigned int)sizeof(objType), &objId) == 3)
        {
            // create
            const VkDebugUtilsObjectNameInfoEXT* obj = pCallbackData->pObjects;
            for (uint32_t i = 0; i < pCallbackData->objectCount; ++i, ++obj)
            {
                ObjectRegistry::Created(obj->objectType, obj->objectHandle);
            }
        }
        else if (sscanf_s(text, "OBJ_STAT Destroy %s obj 0x%llx", objType, (unsigned int)sizeof(objType), &objId) == 2)
        {
            // destroy
            const VkDebugUtilsObjectNameInfoEXT* obj = pCallbackData->pObjects;
            for (uint32_t i = 0; i < pCallbackData->objectCount; ++i, ++obj)
            {
                ObjectRegistry::Destroyed(obj->objectType, obj->objectHandle);
            }
        }
        // TODO: surely DeviceMemory shouldn't be hardcoded >_<
        else if (sscanf_s(text, "OBJ ERROR : For device 0x%llx, %s object 0x%llx has not been destroyed.", &globalId, objType, (unsigned int)sizeof(objType), &objId) == 3)
        {
            // leak (should probably add object name logging too)
            const VkDebugUtilsObjectNameInfoEXT* obj = pCallbackData->pObjects;
            for (uint32_t i = 0; i < pCallbackData->objectCount; ++i, ++obj)
            {
                ObjectRegistry::Leaked(obj->objectType, obj->objectHandle);
            }
        }
    }

#if 0 // allow layout validation errors
    if (!strcmp(text, "GENERAL layout for depth attachment may not give optimal performance."))
        return VK_FALSE; // HACK_DEPTH_STENCIL_GENERAL
    if (!strcmp(text, "Layout for color attachment is GENERAL but should be COLOR_ATTACHMENT_OPTIMAL.") ||
        !strcmp(text, "Layout for input attachment is GENERAL but should be READ_ONLY_OPTIMAL."))
        return VK_FALSE;
#endif

#if 1

    if (messageSeverity & (VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT))
        assertm(false, text);
#endif

    return VK_FALSE;
}
