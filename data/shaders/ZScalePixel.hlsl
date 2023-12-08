#include "VulkanSemantics.hlsl"
#include "VulkanBindings.hlsl"
#include "CopyShared.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   Texture2D           g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   SamplerState        g_colourSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   Texture2D           g_scaleTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   SamplerState        g_scaleSampler : register(s1);

float4 main(VS_TO_FS Input) : SV_TARGET
{
    float2 minmax = g_scaleTexture.Sample(g_scaleSampler, Input.uv).rg;
    float fmin = minmax.r;
    float fmax = minmax.g;
    float frange = fmax - fmin;

    float inputR = g_colourTexture.Sample(g_colourSampler, Input.uv).r;
    float scaleR = (inputR - fmin) / frange;

    return float4(scaleR, scaleR, scaleR, 1);
}
