#pragma once
#include "stdafx.h"
#ifdef _WINDOWS
    #include <vulkan.h>
#else
    // without this vulkan_core.h defines all vulkan types as uint64_t,
    // which means you can't define things like FUNC(VULKAN_TYPE) with multiple types
    #define VK_DEFINE_NON_DISPATCHABLE_HANDLE(object) typedef struct object##_T *object;

    // favour vulkan_wrapper over <vulkan/vulkan.h> globally
    #include "third_party/vulkan/vulkan_wrapper.h"
#endif
#include "VulkanDebugOptions.h"

#define VK_CHECK(code) { VkResult result = (code); assertm(result == VK_SUCCESS, "vulkan call failed with %d", code); }

static const size_t MaxSwapLength = 4;
static const size_t MaxDescriptorSetsToBind = 8;
