#include "VulkanSemantics.hlsl"
#include "VulkanBindings.hlsl"
#include "GodRaysBuildOcclusionShared.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   Texture2D           g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   SamplerState        g_colourSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   Texture2D<uint2>    g_maskTexture : register(t1); // reading as a float, we always get 0 (rdoc also shows S=0x00)
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   SamplerState        g_maskSampler : register(s1);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
{
    float2  g_screenSize;       // display buffer size
};

float4 main(VS_TO_FS Input) : SV_TARGET
{
#ifdef SCREEN_UV_INT // interpolation doesnt seem to work properly for my geometry with interpolated int2 coordinates
    #ifdef YAY_VULKAN
        uint mask = g_maskTexture.Load(int3(Input.uvScreen,0)).r;
    #else
        uint mask = g_maskTexture.Load(int3(Input.uvScreen,0)).g; // stencil is in .g for DXGI_FORMAT_X24_TYPELESS_G8_UINT
    #endif
#elif 1 // hack: do the float conversion in the shader
    int2 pixels;
    pixels.x = (int)(g_screenSize.x * Input.uvScreen.x);
    pixels.y = (int)(g_screenSize.y * Input.uvScreen.y);
    #ifdef YAY_VULKAN
        uint mask = g_maskTexture.Load(int3(pixels,0)).r;
    #else
        uint mask = g_maskTexture.Load(int3(pixels,0)).g;
    #endif
#else // vulkan is fine with sample(), but dx complains
    #ifdef YAY_VULKAN
        uint mask = g_maskTexture.Sample(g_maskSampler, Input.uvScreen).r;
    #else
        uint mask = g_maskTexture.Sample(g_maskSampler, Input.uvScreen).g;
    #endif
#endif

    if (mask == 0) // weird, but what we want
        return g_colourTexture.Sample(g_colourSampler, Input.uvGlow);
    else
        return float4(0,0,0,0);
}
