#include "VulkanSemantics.hlsl"
#include "VulkanBindings.hlsl"
#include "CopyShared.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture, DescriptorSet_Material)   Texture2D           g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture, DescriptorSet_Material)   SamplerState        g_colourSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
{
    float2   offset;
    float2   padding;
};

float4 main(VS_TO_FS Input) : SV_TARGET
{
    // i guess we could calculate these uvs in the vp and save some work here
    float uo = offset.x;
    float vo = offset.y;

    float2 uv0 = Input.uv + float2(0, 0 );
    float2 uv1 = Input.uv + float2(uo,0 );
    float2 uv2 = Input.uv + float2(0 ,vo);
    float2 uv3 = Input.uv + float2(uo,vo);

    // on the first pass, we'll get a mono input, so .r=.g
    // on subsequent passes .rg will be the min/max of the previous pass
    float2 s0 = g_colourTexture.Sample(g_colourSampler, uv0).rg;
    float2 s1 = g_colourTexture.Sample(g_colourSampler, uv1).rg;
    float2 s2 = g_colourTexture.Sample(g_colourSampler, uv2).rg;
    float2 s3 = g_colourTexture.Sample(g_colourSampler, uv3).rg;

    return float4(
        min(min(min(s0.r, s1.r), s2.r), s3.r),
        max(max(max(s0.g, s1.g), s2.g), s3.g),
        0,
        0);
}
