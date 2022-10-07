#pragma once

// platform neutral
#if defined(_DEBUG)
    // use renderer api to store names with objects (for renderdoc etc)
    #define DEBUG_USE_OBJECT_NAMES

    // create renderdoc event markers
    #define DEBUG_USE_EVENT_MARKERS

    // adds validation to DEBUG_USE_EVENT_MARKERS (to check push/pops match)
    #define DEBUG_USE_DEBUG_MARKER_VECTOR

    // uncomment to run full speed in debug (else: caps to 60hz)
    //#define DEBUG_DISABLE_FPS_CAP

    //#define DEBUG_REFLECTION_DUMP
#endif

// platform specific
#ifdef VULKAN
    #include "RenderAPI/Vulkan/Abstractions/VulkanDebugOptions.h"
#else
    #include "RenderAPI/DX11/DX11DebugOptions.h"
#endif
