#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

namespace VulkanDebug
{
    extern const char* ValidationLayerName;

    void Init();
    bool SupportsValidationLayers();

    void InstanceProbe(std::vector<const char*>& extensions);
    void InstanceInit(VkInstance vkInstance);
    void InstanceDone(VkInstance vkInstance);

    void DeviceProbe(VkPhysicalDevice vkPhysicalDevice, std::vector<const char*>& extensions);
    void DeviceInit(VkDevice vkDevice);

    void WhitelistValidationError(int32_t messageIdNumber, const char* searchString);
    bool WhitelistContains(const char* searchString);

    void SetObjectName(VkObjectType objectType, uint64_t object, const char* name);
    void MarkerBegin(const char* text, VkCommandBuffer vkCommandBuffer);
    void MarkerEnd(VkCommandBuffer vkCommandBuffer);
}