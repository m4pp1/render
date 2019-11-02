#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

namespace ObjectRegistry
{
    void Created(const VkObjectType objectType, const uint64_t objectHandle);
    void Destroyed(const VkObjectType objectType, const uint64_t objectHandle);
    void Leaked(const VkObjectType objectType, const uint64_t objectHandle);
    void Reset();
}