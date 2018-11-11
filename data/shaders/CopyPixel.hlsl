#include "VulkanSemantics.hlsl"
#include "VulkanBindings.hlsl"

#ifdef COPY_RRR // annoyingly, this seems to be necessary
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture, DescriptorSet_Material)   Texture2D<float>    g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture, DescriptorSet_Material)   SamplerState        g_colourSampler : register(s0);
#else
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture, DescriptorSet_Material)   Texture2D           g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture, DescriptorSet_Material)   SamplerState        g_colourSampler : register(s0);
#endif

struct PS_INPUT
{
    VK_LOCATION(0) float4  pos : SV_POSITION;
    VK_LOCATION(1) float2  uv  : TEXCOORD0;
};

float4 main(PS_INPUT Input) : SV_TARGET
{
    return g_colourTexture.Sample(g_colourSampler, Input.uv);
}
