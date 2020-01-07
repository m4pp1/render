#pragma once
#include "stdafx.h"
#include <vulkan.h>

#define VK_CHECK(code) { VkResult result = (code); assert(result == VK_SUCCESS); }

#define VK_DESCRIPTOR_SET_DEBUG_INFO
