#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

class Instance
{
public:
    Instance();
    ~Instance();

    VkInstance Get() const { return m_vkInstance; }
    bool ValidationLayersEnabled() const { return m_validationLayersEnabled; }

    static void GatherLayerProperties(std::vector<VkLayerProperties>& layerProperties);
    static void GatherExtensionProperties(const char* layerNameOrNull, std::vector<VkExtensionProperties>& extensionProperties);
    static void GatherAllLayersExtensionProperties(std::vector<VkExtensionProperties>& extensionProperties);

private:
    VkInstance m_vkInstance;
    bool m_validationLayersEnabled;
};
