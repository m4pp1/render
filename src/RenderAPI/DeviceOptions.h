// consider 'enabled features', not DebugOptions
#pragma once

#define USE_SRGB

//#define DEVICE_USE_32BIT_FLOAT_TARGETS // otherwise use 16bit, which looks about as good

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

// it's possible to downscale the target, 
// assumption is this will be used to render the entire render graph at a reduced resolution
// then it'll be scaled up when applied to the swapchain
//
// NOTE: this is best left enabled, parts of the render graph are downscaled now, 
// but most of the post-processing still isn't, which causes all manner of problems
// i've improved the situation, but it's still not great
#define DEVICE_USE_DOWNSCALE
