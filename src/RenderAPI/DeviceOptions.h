// consider 'enabled features', not DebugOptions
#pragma once

#define USE_SRGB

//#define DEFERRED_LIGHTING // disabled for vulkan
//#define DEFERRED_LIGHTING_DEBUG_POS_BUFFER

#define DEFERRED_LIGHTING_FLOAT_NORMALS // specular highlights pixelate without this
//#define DEVICE_USE_32BIT_FLOAT_TARGETS // otherwise use 16bit, which looks about as good

#ifdef DEFERRED_LIGHTING // these use normals, so we need deferred render
    #define USE_SSAO
    #define TOON
    #define ANTI_ALIAS
    #define GOD_RAYS
#endif

#define BLOOM

#define CHROMATIC_SHIFT

// TODO: i think this may be wrong, but it looks better
#define SRGB_PRESENT
