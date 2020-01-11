#pragma once
#include "stdafx.h"
#include <vulkan.h>
#include "VulkanDebugOptions.h"

#define VK_CHECK(code) { VkResult result = (code); assert(result == VK_SUCCESS); }
