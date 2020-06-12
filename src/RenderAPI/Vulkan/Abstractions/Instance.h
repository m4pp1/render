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

private:
    VkInstance m_vkInstance;
    bool m_validationLayersEnabled;
};
