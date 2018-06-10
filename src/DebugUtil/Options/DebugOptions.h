#pragma once

#if defined(_DEBUG)
    #define DEBUG_CREATE_DEBUG_DEVICE
    #define DEBUG_BREAK_ON_ERROR
    //#define DEBUG_BREAK_ON_WARNING // this will trip a lot due to duplicate debug names, so you'll have to skip all those first :(

    #define DEBUG_USE_OBJECT_NAMES
    #define DEBUG_USE_EVENT_MARKERS

    #define DEBUG_ALLOW_SHADER_REBUILD

    #define DEBUG_USE_DEBUG_MARKER_VECTOR // validation only

    #define DEBUG_DISABLE_FPS_CAP
#endif
