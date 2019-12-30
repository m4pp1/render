// consider 'enabled features', not DebugOptions
#pragma once

#define USE_SRGB

// TODO: probably DEFERRED_LIGHTING* defines should be moved elsewhere (see below though, DEFERRED_LIGHTING itself is dead)
//#define DEFERRED_LIGHTING // disabled for vulkan  << this is now defined elsewhere, do not attempt to define here.
//#define DEFERRED_LIGHTING_DEBUG_POS_BUFFER //       << consequently, wherever we check this we must also check DEFERRED_LIGHTING (somehow)

#define DEFERRED_LIGHTING_FLOAT_NORMALS // specular highlights pixelate without this
//#define DEVICE_USE_32BIT_FLOAT_TARGETS // otherwise use 16bit, which looks about as good

// >> these defines are all legacy from Feature/
#ifdef DEFERRED_LIGHTING // these use normals, so we need deferred render
    #define USE_SSAO
    #define TOON
    #define ANTI_ALIAS
    #define GOD_RAYS
#endif
#define BLOOM
#define CHROMATIC_SHIFT
// <<

// i'd had my doubts about this for a while, but if we're sampling textures as srgb, that will pow(2.2)
// so we need a pow(1/2.2) prior to present.
// this is what is advocated 
// - by microsoft: https://docs.microsoft.com/en-us/windows/desktop/direct3ddxgi/converting-data-color-space
// - by vulkan: https://vulkan-tutorial.com/Drawing_a_triangle/Presentation/Swap_chain
//   (though their sample shies away from actually using srgb and uses unorm)
// - my mjp: https://mynameismjp.wordpress.com/the-museum/samples-tutorials-tools/xna-hdr/
//   in the last zip, DeviceManager.cpp specifies a UNORM_SRGB backbuffer format
//   passed to dx swapchain create
#define SRGB_PRESENT
