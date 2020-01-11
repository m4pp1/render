#pragma once

#ifdef _DEBUG
    // allocator tracking
    #define VULKAN_ALLOCATOR_TRACKING

    // retain debug information in descriptor sets
    // VK_VALIDATE_BINDINGS relies on this
    #define VK_DESCRIPTOR_SET_DEBUG_INFO

    // it may still not be supported, but at least request it
    #define VULKAN_ALLOW_VALIDATION
#endif
