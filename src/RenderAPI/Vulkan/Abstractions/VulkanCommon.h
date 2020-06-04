#pragma once
#include "stdafx.h"
#include <vulkan.h>
#include "VulkanDebugOptions.h"

#define VK_CHECK(code) { VkResult result = (code); assertm(result == VK_SUCCESS, "vulkan call failed with %d", code); }

static const size_t MaxSwapLength = 4;
static const size_t MaxDescriptorSetsToBind = 8;
