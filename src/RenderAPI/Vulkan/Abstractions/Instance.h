#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#include <vulkan_win32.h>

class Instance
{
public:
    static const char* ValidationLayerName;

    Instance();
    ~Instance();

    VkInstance Get() const { return m_vkInstance; }
    bool ValidationLayersEnabled() const { return m_validationLayersEnabled; }

private:
    bool SupportsValidationLayers();

    void InitDebugCallback();
    void DoneDebugCallback();

    static VKAPI_ATTR VkBool32 VKAPI_CALL StaticDebugCallback(
        VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
        VkDebugUtilsMessageTypeFlagsEXT messageType,
        const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
        void* pUserData)
    {
        Instance* pThis = (Instance*)pUserData;
        assert(pThis);
        return pThis->DebugCallback(messageSeverity, messageType, pCallbackData, pUserData);
    }

    VKAPI_ATTR VkBool32 VKAPI_CALL DebugCallback(
        VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
        VkDebugUtilsMessageTypeFlagsEXT messageType,
        const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
        void* pUserData);

private:
    VkInstance m_vkInstance;
    bool m_validationLayersEnabled;

    VkDebugUtilsMessengerEXT m_vkCallback;
};
