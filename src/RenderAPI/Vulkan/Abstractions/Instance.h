#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

class Instance
{
public:
    static const char* ValidationLayerName;

    Instance();
    ~Instance();

    VkInstance Get() const { return m_vkInstance; }
    bool ValidationLayersEnabled() const { return m_validationLayersEnabled; }

private:
    enum ELoggingType
    {
        LoggingType_DebugUtils,
        LoggingType_DebugReport,
        num_LoggingType
    };

    bool SupportsValidationLayers() const;
    ELoggingType GetLoggingSupport() const;

    void InitDebugCallback();
    void DoneDebugCallback();

    static VKAPI_ATTR VkBool32 VKAPI_CALL StaticDebugUtilsCallback(
        VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
        VkDebugUtilsMessageTypeFlagsEXT messageType,
        const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
        void* pUserData);

    static VKAPI_ATTR VkBool32 VKAPI_CALL StaticDebugReportCallback(
        VkDebugReportFlagsEXT flags, VkDebugReportObjectTypeEXT type,
         uint64_t object, size_t location, int32_t message_code,
         const char *layer_prefix, const char *message, void * user_data);

private:
    VkInstance m_vkInstance;
    bool m_validationLayersEnabled;
    ELoggingType m_loggingType;

    VkDebugUtilsMessengerEXT m_vkDebugUtilsCallback;
    VkDebugReportCallbackEXT m_vkDebugReportCallback;
};
