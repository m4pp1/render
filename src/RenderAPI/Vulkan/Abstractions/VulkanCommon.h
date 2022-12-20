#pragma once
#include "stdafx.h"

// without this vulkan_core.h defines all vulkan types as uint64_t,
// which means you can't define things like FUNC(VULKAN_TYPE) with multiple types
#define VK_DEFINE_NON_DISPATCHABLE_HANDLE(object) typedef struct object##_T *object;

#ifdef _WINDOWS
    #include <vulkan.h>
#else
    #include <volk.h>
#endif

#if VK_HEADER_VERSION > 135
    // >> fudge for change to vulkan_core.h after this version. terrible, but isolated
    static const int VK_DESCRIPTOR_TYPE_BEGIN_RANGE = VK_DESCRIPTOR_TYPE_SAMPLER;
    static const int VK_DESCRIPTOR_TYPE_END_RANGE = VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT;
    static const int VK_DESCRIPTOR_TYPE_RANGE_SIZE = (VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT - VK_DESCRIPTOR_TYPE_SAMPLER + 1);

    const int VK_DEBUG_REPORT_OBJECT_TYPE_END_RANGE_EXT = VK_DEBUG_REPORT_OBJECT_TYPE_VALIDATION_CACHE_EXT_EXT + 1;
    // <<
#endif

#include "VulkanDebugOptions.h"

#define VK_CHECK(code) { VkResult result = (code); assertm(result == VK_SUCCESS, "vulkan call failed with %d", code); }

static const size_t MaxSwapLength = 4;
static const size_t MaxDescriptorSetsToBind = 8;
