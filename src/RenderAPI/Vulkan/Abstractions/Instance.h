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
    bool SupportsValidationLayers() const;

private:
    VkInstance m_vkInstance;
    bool m_validationLayersEnabled;
};
