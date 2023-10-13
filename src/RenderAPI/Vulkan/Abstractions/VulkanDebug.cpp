#include "stdafx.h"
#include "VulkanDebug.h"
#include "Instance.h"
#include "System/Log.h"

#ifdef USE_VOLK
    // vkEnumerateInstanceLayerProperties() seems to crash on android without volk
    #include "third_party/volk/volk.h"
#endif

#define ALLOW_DEBUG_UTILS // seems DEBUG_REPORT is better in some cases (note: renderdoc uses ALLOW_DEBUG_UTILS)
#define DEBUG_REPORT_DEBUG_BIT // if using DebugReport (instead of DebugUtils), add extreme debug bit (couldn't see an equivalent in DebugUtils)

//#define REQUEST_DEBUG_MARKER_EVEN_IF_DEBUG_UTILS_PRESENT // think this is breaking nsight, it's a bit weird anyway

#define DEBUG_LOG_EXTENSIONS

#define ASSERT_ON_VALIDATION_ERROR

namespace VulkanDebug
{
    namespace Whitelist
    {
        struct Entry
        {
            int32_t messageIdNumber;
            const char* searchString;
        };
        std::vector<Entry> gList;

        void Add(int32_t messageIdNumber, const char* searchString)
        {
            Entry entry = { messageIdNumber, searchString };
            gList.push_back(entry);
        }

        bool Found(int32_t messageIdNumber)
        {
            for (const Entry& entry : gList)
                if (entry.messageIdNumber == messageIdNumber)
                    return true;
            return false;
        }

        bool Found(const char* text)
        {
            for (const Entry& entry : gList)
                if (strstr(text, entry.searchString))
                    return true;
            return false;
        }
    }

    namespace DebugUtils
    {
        VkDebugUtilsMessengerEXT g_callback;
        PFN_vkSetDebugUtilsObjectNameEXT g_setObjectNameFunc;
        PFN_vkCmdBeginDebugUtilsLabelEXT g_markerBeginFunc;
        PFN_vkCmdEndDebugUtilsLabelEXT g_markerEndFunc;

        VKAPI_ATTR VkBool32 VKAPI_CALL LogCallback(
                VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
                VkDebugUtilsMessageTypeFlagsEXT messageType,
                const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
                void* pUserData)
        {
            const char* text = pCallbackData->pMessage;

            // random note: building the validation layers can sometimes aid debugging fiddly cases
            // - clone https://github.com/KhronosGroup/Vulkan-ValidationLayers
            // - use 'git tag' to find a version to match your sdk, then 'git checkout <TAG>'
            // - build, following instructions the above apge
            // - in practice the files didn't seem to match, so:
            //   temporarily replace the VkLayer_khronos_validation.dll in your VulkanSDK folder (ie. backup first)
            // - run

            if (Whitelist::Found(pCallbackData->messageIdNumber))
                return VK_FALSE;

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
                if (sscanf(pCallbackData->pMessage, "image 0x%x", &image) == 1)
                {
                extern std::map<uint64_t, std::string> gObjectName[VK_DEBUG_REPORT_OBJECT_TYPE_END_RANGE_EXT + 1];
                Log("0x%x: %s\n", image, gObjectName[VK_DEBUG_REPORT_OBJECT_TYPE_IMAGE_EXT][image].c_str());
                }*/
            }

            #ifdef ASSERT_ON_VALIDATION_ERROR
            if (messageSeverity & (VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT))
                assertm(false, "validation error, see above");
            #endif

            if (messageSeverity & (VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT))
            {
                Log("%s: %s\n",
                    (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT) ? "[INFO]" : "[VERB]",
                    pCallbackData->pMessage);
                pCallbackData = pCallbackData;
            }

            return VK_FALSE;
        }

        void InstanceInit(VkInstance vkInstance)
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
            createInfo.pfnUserCallback = LogCallback;
            createInfo.pUserData = nullptr;

            PFN_vkCreateDebugUtilsMessengerEXT func;
            #ifdef USE_VOLK
            func = vkCreateDebugUtilsMessengerEXT;
            #else
            func = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(vkInstance, "vkCreateDebugUtilsMessengerEXT");
            #endif
            assert(func);

            VK_CHECK(func(vkInstance, &createInfo, nullptr, &g_callback));
        }

        void InstanceDone(VkInstance vkInstance)
        {
            PFN_vkDestroyDebugUtilsMessengerEXT func;
            #ifdef USE_VOLK
            func = vkDestroyDebugUtilsMessengerEXT;
            #else
            func = (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(vkInstance, "vkDestroyDebugUtilsMessengerEXT");
            #endif
            assert(func);
            func(vkInstance, g_callback, nullptr);
        }

        void DeviceInit(VkDevice vkDevice)
        {
            g_setObjectNameFunc = (PFN_vkSetDebugUtilsObjectNameEXT) vkGetDeviceProcAddr(vkDevice, "vkSetDebugUtilsObjectNameEXT");
            g_markerBeginFunc = (PFN_vkCmdBeginDebugUtilsLabelEXT)vkGetDeviceProcAddr(vkDevice, "vkCmdBeginDebugUtilsLabelEXT");
            g_markerEndFunc = (PFN_vkCmdEndDebugUtilsLabelEXT)vkGetDeviceProcAddr(vkDevice, "vkCmdEndDebugUtilsLabelEXT");
        }
    }

    namespace DebugReport
    {
        VkDebugReportCallbackEXT g_callback;

        VKAPI_ATTR VkBool32 VKAPI_CALL StaticDebugReportCallback(
                VkDebugReportFlagsEXT flags, VkDebugReportObjectTypeEXT type,
                uint64_t object, size_t location, int32_t message_code,
                const char *layer_prefix, const char *message, void * user_data)
        {
            Log("%s\n", message);

            #ifdef ASSERT_ON_VALIDATION_ERROR
            if (flags & (VK_DEBUG_REPORT_ERROR_BIT_EXT | VK_DEBUG_REPORT_WARNING_BIT_EXT))
            {
                if (Whitelist::Found(message))
                {
                    // ignore whitelisted error
                }
                else
                    assertm(false, "validation error, see above");
            }
            #endif

            return VK_FALSE;
        }

        void InstanceInit(VkInstance vkInstance)
        {
            VkDebugReportCallbackCreateInfoEXT createInfo = {};
            createInfo.sType = VK_STRUCTURE_TYPE_DEBUG_REPORT_CREATE_INFO_EXT;
            createInfo.flags =
                    VK_DEBUG_REPORT_INFORMATION_BIT_EXT |
                    VK_DEBUG_REPORT_WARNING_BIT_EXT |
                    VK_DEBUG_REPORT_PERFORMANCE_WARNING_BIT_EXT | // doesn't seem as good as VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT, but worth having
                    VK_DEBUG_REPORT_ERROR_BIT_EXT;
            #ifdef DEBUG_REPORT_DEBUG_BIT
            createInfo.flags |= VK_DEBUG_REPORT_DEBUG_BIT_EXT; // extreme debug!
            #endif
            createInfo.pfnCallback = StaticDebugReportCallback;

            PFN_vkCreateDebugReportCallbackEXT func;
            func = (PFN_vkCreateDebugReportCallbackEXT)vkGetInstanceProcAddr(vkInstance, "vkCreateDebugReportCallbackEXT");
            VK_CHECK(func(vkInstance, &createInfo, nullptr, &g_callback));
        }

        void InstanceDone(VkInstance vkInstance)
        {
            PFN_vkDestroyDebugReportCallbackEXT func;
            func = (PFN_vkDestroyDebugReportCallbackEXT)vkGetInstanceProcAddr(vkInstance, "vkDestroyDebugReportCallbackEXT");
            assert(func);
            func(vkInstance, g_callback, nullptr);
        }
    }

    namespace DebugMarker
    {
        bool g_foundLayer;
        PFN_vkDebugMarkerSetObjectNameEXT g_setObjectNameFunc;
        PFN_vkCmdDebugMarkerBeginEXT g_markerBeginFunc;
        PFN_vkCmdDebugMarkerEndEXT g_markerEndFunc;

        void DeviceInit(VkDevice vkDevice)
        {
            #ifdef USE_VOLK
            // beware: under android this will only resolve when running in RenderDoc etc (not from a normal debugger launch)
            if (g_foundLayer)
            {
                g_setObjectNameFunc = vkDebugMarkerSetObjectNameEXT;
                g_markerBeginFunc = vkCmdDebugMarkerBeginEXT;
                g_markerEndFunc = vkCmdDebugMarkerEndEXT;
            }
            #else
            g_setObjectNameFunc = (PFN_vkDebugMarkerSetObjectNameEXT)vkGetDeviceProcAddr(vkDevice, "vkDebugMarkerSetObjectNameEXT");
            g_markerBeginFunc = (PFN_vkCmdDebugMarkerBeginEXT)vkGetDeviceProcAddr(vkDevice, "vkCmdDebugMarkerBeginEXT");
            g_markerEndFunc = (PFN_vkCmdDebugMarkerEndEXT)vkGetDeviceProcAddr(vkDevice, "vkCmdDebugMarkerEndEXT");
            #endif
        }
    }

    enum ELoggingType
    {
        LoggingType_None,
        LoggingType_DebugUtils,
        LoggingType_DebugReport,
    } g_loggingType = LoggingType_None;
    VkDevice g_device;

#if 0
    const int VK_DEBUG_REPORT_OBJECT_TYPE_BEGIN_RANGE_EXT = VK_DEBUG_REPORT_OBJECT_TYPE_UNKNOWN_EXT;
    const int VK_DEBUG_REPORT_OBJECT_TYPE_END_RANGE_EXT = VK_DEBUG_REPORT_OBJECT_TYPE_DEBUG_REPORT_EXT;
    const int VK_DEBUG_REPORT_OBJECT_TYPE_RANGE_SIZE_EXT = (VK_DEBUG_REPORT_OBJECT_TYPE_DEBUG_REPORT_EXT - VK_DEBUG_REPORT_OBJECT_TYPE_UNKNOWN_EXT + 1);
#endif

    // TODO: this should be debug only, and used by debug reporting in Instance
    // for now this is in a global as it's easier to get from the watch window
    typedef std::map<uint64_t, std::string> ObjectHandleToName;
    ObjectHandleToName gObjectName[VK_DEBUG_REPORT_OBJECT_TYPE_END_RANGE_EXT + 1];

    const char* ValidationLayerName = "VK_LAYER_KHRONOS_validation";

    void Init()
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
        // 
        // - retesting this in 2022, finding that both vkEnumerateInstanceLayerProperties() and vkCreateInstance crash without volk.
        //   this suggests none of the vulkan function pointers are setup by default and they need manually fetching from the dll as volk does.
        //   i'd tolerate doing this for extension functions, but it seems excessive for all vulkan calls.
        //   - https://github.com/zeux/volk makes reference to "validation", idk if he's advocating loading the validation layer instead of libvulkan
        //   - https://developer.android.com/ndk/guides/graphics/validation-layer.html also mentions "validation", 
        //     but involves downloading libVkLayer_khronos_validation.so and getting this into your apk, which sounds fiddly, 
        //     but if they can be matched might be the way to go. certainly "vkCreateInstance" exists in that .so
        //     i don't really know enough about how layers work :P
        VkResult result = volkInitialize();
        assert(result == VK_SUCCESS);
        #endif
    }

    bool SupportsValidationLayers()
    {
        std::vector<VkLayerProperties> availableLayers;
        Instance::GatherLayerProperties(availableLayers);

        bool found = false;

        Log("Checking for validation layers...\n");
        for(const VkLayerProperties& layer : availableLayers)
        {
            #ifdef DEBUG_LOG_EXTENSIONS
            const char* layerName =  layer.layerName; // passing 'nullptr' instead gets global ones
            Log("Layer: %s\n", layer.layerName);

            std::vector<VkExtensionProperties> availableExtensions;
            Instance::GatherExtensionProperties(layerName, availableExtensions);

            for(const VkExtensionProperties& extension : availableExtensions)
                Log("- %s#%d\n", extension.extensionName, extension.specVersion);
            #endif

            if (!strcmp(layerName, ValidationLayerName))
                found = true;
        }

        #if 1 // on android i didn't get anything extra here, but it's what vulkan-samples appeared to use
        {
            Log("Checking in null layer\n");

            std::vector<VkExtensionProperties> availableExtensions;
            Instance::GatherExtensionProperties(nullptr, availableExtensions);

            #ifdef DEBUG_LOG_EXTENSIONS
            for (const VkExtensionProperties& extension : availableExtensions)
                Log("- %s#%d\n", extension.extensionName, extension.specVersion);
            #endif
        }
        #endif

        Log("SupportsValidationLayers() returned %d\n", found);

        return found;
    }

    void InstanceProbe(std::vector<const char*>& extensions)
    {
        std::vector<VkExtensionProperties> availableExtensionProperties;
        Instance::GatherExtensionProperties(nullptr, availableExtensionProperties);

        g_loggingType = LoggingType_None;

        bool supportsDebugReport = false;
        #ifdef DEBUG_LOG_EXTENSIONS
        Log("Layer: none\n");
        #endif
        for(const VkExtensionProperties& extension : availableExtensionProperties)
        {
            #ifdef DEBUG_LOG_EXTENSIONS
            Log("- %s#%d\n", extension.extensionName, extension.specVersion);
            #endif

            #ifdef ALLOW_DEBUG_UTILS
            // check for primary support
            if (!strcmp(extension.extensionName, VK_EXT_DEBUG_UTILS_EXTENSION_NAME))
                g_loggingType = LoggingType_DebugUtils;
            #endif

            // fallback support
            if (!strcmp(extension.extensionName, VK_EXT_DEBUG_REPORT_EXTENSION_NAME))
                supportsDebugReport = true;
        }

        if (g_loggingType == LoggingType_None && supportsDebugReport)
            g_loggingType = LoggingType_DebugReport;

        switch(g_loggingType)
        {
        case LoggingType_None:
            break;
        case LoggingType_DebugUtils:
            extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
            #ifdef REQUEST_DEBUG_MARKER_EVEN_IF_DEBUG_UTILS_PRESENT // think this is breaking nsight
            // 1.3.239.0 fix: has started failing during creating physical device because we didn't request this during instance creation
            if (supportsDebugReport)
                extensions.push_back(VK_EXT_DEBUG_REPORT_EXTENSION_NAME);
            #endif
            break;
        case LoggingType_DebugReport:
            extensions.push_back(VK_EXT_DEBUG_REPORT_EXTENSION_NAME);
            break;
        }
    }

    void InstanceInit(VkInstance vkInstance)
    {
        #ifdef USE_VOLK
        volkLoadInstance(vkInstance);
        #endif

        // https://github.com/KhronosGroup/Vulkan-Samples/blob/master/framework/core/instance.cpp
        // suggests passing this in .pNext of VkInstanceCreateInfo.
        // i'm not going to do that
        switch(g_loggingType)
        {
        case LoggingType_None:
            break;
        case LoggingType_DebugUtils:
            DebugUtils::InstanceInit(vkInstance);
            break;
        case LoggingType_DebugReport:
            DebugReport::InstanceInit(vkInstance);
            break;
        }
    }

    void InstanceDone(VkInstance vkInstance)
    {
        switch(g_loggingType)
        {
        case LoggingType_None:
            break;
        case LoggingType_DebugUtils:
            DebugUtils::InstanceDone(vkInstance);
            break;
        case LoggingType_DebugReport:
            DebugReport::InstanceDone(vkInstance);
            break;
        }
    }

    void DeviceProbe(VkPhysicalDevice vkPhysicalDevice, std::vector<const char*>& extensions)
    {
        DebugMarker::g_foundLayer = false;

        #if defined(ALLOW_DEBUG_UTILS) && !defined(REQUEST_DEBUG_MARKER_EVEN_IF_DEBUG_UTILS_PRESENT)
        if (g_loggingType == LoggingType_DebugUtils)
        {
            // we've found DebugUtils (though we haven't run DebugUtils::DeviceInit() yet)
            // ultimately
            // - DebugUtils::g_setObjectNameFunc # VulkanDebug::SetObjectName() checks this first
            // - DebugUtils::g_markerBeginFunc   # VulkanDebug::MarkerBegin() checks this first
            // so adding the extension for debug marker (and running code later later in DebugMarker::DeviceInit()) is redundant
            // and (as far as nsight is concerned) invalid.
            // assert is just a sanity check they completed successfully, if not it's possibly legit we try debug marker
            return;
        }
        #endif

        Log("Device extensions\n");
        uint32_t extCount = 0;
        vkEnumerateDeviceExtensionProperties(vkPhysicalDevice, nullptr, &extCount, nullptr);
        std::vector<VkExtensionProperties> foundExtensions(extCount);
        if (vkEnumerateDeviceExtensionProperties(vkPhysicalDevice, nullptr, &extCount, &foundExtensions.front()) == VK_SUCCESS)
        {
            for (auto ext : foundExtensions)
            {
                Log("- %s\n", ext.extensionName);

                if (!strcmp(ext.extensionName, VK_EXT_DEBUG_MARKER_EXTENSION_NAME))
                    DebugMarker::g_foundLayer = true;
            }
        }

        if (DebugMarker::g_foundLayer)
            extensions.push_back(VK_EXT_DEBUG_MARKER_EXTENSION_NAME);
    }

    void DeviceInit(VkDevice vkDevice)
    {
#ifdef USE_VOLK
        volkLoadDevice(vkDevice);
#endif

        g_device = vkDevice;

        if (g_loggingType == LoggingType_DebugUtils)
        {
            DebugUtils::DeviceInit(vkDevice);

            #if defined(ALLOW_DEBUG_UTILS) && !defined(REQUEST_DEBUG_MARKER_EVEN_IF_DEBUG_UTILS_PRESENT)
            return;
            #endif
        }

        DebugMarker::DeviceInit(vkDevice);
    }

    void WhitelistValidationError(int32_t messageIdNumber, const char* searchString)
    {
        Whitelist::Add(messageIdNumber, searchString);
    }

    bool WhitelistContains(const char* searchString)
    {
        return Whitelist::Found(searchString);
    }

    void SetObjectName(VkObjectType objectType, uint64_t object, const char* name)
    {
        char buf[512];
        sprintf_s(buf, "%08x %s", (int)object, name);
        name = buf;

        if (DebugUtils::g_setObjectNameFunc)
        {
            VkDebugUtilsObjectNameInfoEXT marker = { VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT };
            marker.objectType = objectType;
            marker.objectHandle = object;
            marker.pObjectName = name;
            DebugUtils::g_setObjectNameFunc(g_device, &marker);
        }
        else if (DebugMarker::g_setObjectNameFunc)
        {
            VkDebugMarkerObjectNameInfoEXT marker = { VK_STRUCTURE_TYPE_DEBUG_MARKER_OBJECT_NAME_INFO_EXT };
            marker.objectType = (VkDebugReportObjectTypeEXT)objectType; // these map alarmingly well
            marker.object = object;
            marker.pObjectName = name;
            DebugMarker::g_setObjectNameFunc(g_device, &marker);
        }

        gObjectName[objectType][object] = name;
    }

    void MarkerBegin(const char* text, VkCommandBuffer vkCommandBuffer)
    {
        if (DebugUtils::g_markerBeginFunc)
        {
            VkDebugUtilsLabelEXT markerInfo = {}; // conveniently initialises color to 0 'ignored'
            markerInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT;
            markerInfo.pLabelName = text;

            DebugUtils::g_markerBeginFunc(vkCommandBuffer, &markerInfo);
        }
        else if (DebugMarker::g_markerBeginFunc)
        {
            VkDebugMarkerMarkerInfoEXT markerInfo = {};
            markerInfo.sType = VK_STRUCTURE_TYPE_DEBUG_MARKER_MARKER_INFO_EXT;
            markerInfo.pMarkerName = text;

            DebugMarker::g_markerBeginFunc(vkCommandBuffer, &markerInfo);
        }
    }

    void MarkerEnd(VkCommandBuffer vkCommandBuffer)
    {
        if (DebugUtils::g_markerEndFunc)
        {
            DebugUtils::g_markerEndFunc(vkCommandBuffer);
        }
        else if (DebugMarker::g_markerEndFunc)
        {
            DebugMarker::g_markerEndFunc(vkCommandBuffer);
        }
    }
}
