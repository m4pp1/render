#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#include <vulkan_win32.h>
#include "Callstack.h"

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
    CallstackResolve m_callstackResolve;

    struct AllocatedObjectKey
    {
        AllocatedObjectKey(const VkDebugUtilsObjectNameInfoEXT* obj)
        {
            objectType = obj->objectType;
            objectHandle = obj->objectHandle;
        }

        bool operator<(const AllocatedObjectKey& right) const
        {
            if (objectType < right.objectType)
                return true;
            else if (objectType > right.objectType)
                return false;
            else
                return objectHandle < right.objectHandle;

            return false;
        }

        VkObjectType    objectType;
        uint64_t        objectHandle;
    };

    struct AllocatedObjectValue
    {
        ULONG           callstackHash;
    };
    typedef std::map<AllocatedObjectKey, AllocatedObjectValue> TAllocatedObjectsMap;
    TAllocatedObjectsMap m_allocatedObjects;

    VkInstance m_vkInstance;
    bool m_validationLayersEnabled;

    VkDebugUtilsMessengerEXT m_vkCallback;
};
