#include "stdafx.h"
#include "Instance.h"
#include "System/Log.h"

#ifdef NDEBUG
const bool EnableValidationLayers = false;
#else
const bool EnableValidationLayers = true;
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

    if (SupportsValidationLayers())
    {
        requiredExtensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        requiredExtensions.push_back(VK_EXT_DEBUG_REPORT_EXTENSION_NAME);
        requiredLayers.push_back(ValidationLayerName);
        m_validationLayersEnabled = true;
    }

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

    if (EnableValidationLayers && messageSeverity == VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT)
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

        char objType[1024];
        int globalId, objId;
        if (sscanf_s(text, "OBJ[0x%x] : CREATE %s object 0x%x", &globalId, objType, (unsigned int)sizeof(objType), &objId) == 3)
        {
            // create
            ULONG callstackHash = m_callstackResolve.RegisterCurrentCallstack(4);

            const VkDebugUtilsObjectNameInfoEXT* obj = pCallbackData->pObjects;
            for (uint32_t i = 0; i < pCallbackData->objectCount; ++i, ++obj)
            {
                AllocatedObjectKey key(obj);

                AllocatedObjectValue value;
                value.callstackHash = callstackHash;

                assert(m_allocatedObjects.find(key) == m_allocatedObjects.end());
                m_allocatedObjects[key] = value;
            }
        }
        else if (sscanf_s(text, "OBJ_STAT Destroy %s obj 0x%x", objType, (unsigned int)sizeof(objType), &objId) == 2)
        {
            // destroy
            const VkDebugUtilsObjectNameInfoEXT* obj = pCallbackData->pObjects;
            for (uint32_t i = 0; i < pCallbackData->objectCount; ++i, ++obj)
            {
                AllocatedObjectKey key(obj);

                TAllocatedObjectsMap::const_iterator iter = m_allocatedObjects.find(key);
                assert(iter != m_allocatedObjects.end());

                m_allocatedObjects.erase(iter);
            }
        }
        else if (sscanf_s(text, "OBJ ERROR : For device 0x%x, DeviceMemory object 0x%x has not been destroyed.", &globalId, &objId) == 2)
        {
            // leak (should probably add object name logging too)
            const VkDebugUtilsObjectNameInfoEXT* obj = pCallbackData->pObjects;
            for (uint32_t i = 0; i < pCallbackData->objectCount; ++i, ++obj)
            {
                AllocatedObjectKey key(obj);

                TAllocatedObjectsMap::const_iterator iter = m_allocatedObjects.find(key);
                assert(iter != m_allocatedObjects.end());

                OutputDebugStringA("LEAK! see previous line for resource, see below for callstack\n");
                const CallstackResolve::TResolvedCallstack* callstack = m_callstackResolve.Get(iter->second.callstackHash);
                assert(callstack);
                for (CallstackResolve::TResolvedCallstack::const_iterator iter = callstack->begin(); iter != callstack->end(); ++iter)
                {
                    OutputDebugStringA("  ");
                    OutputDebugStringA(iter->c_str());
                    OutputDebugStringA("\n");
                }

                assert(false);
            }
        }
    }

#if 1
    //if (!strcmp(text, "GENERAL layout for depth attachment may not give optimal performance."))
    //    return VK_FALSE; // HACK_DEPTH_STENCIL_GENERAL

    if (messageSeverity & (VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT))
        assertm(false, text);
#endif

    return VK_FALSE;
}
