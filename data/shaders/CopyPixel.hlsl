#include "VulkanSemantics.hlsl"
#include "VulkanBindings.hlsl"
#include "CopyShared.hlsl"

#ifdef COPY_RRR // annoyingly, this seems to be necessary
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture, DescriptorSet_Material)   Texture2D<float>    g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture, DescriptorSet_Material)   SamplerState        g_colourSampler : register(s0);
#else
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture, DescriptorSet_Material)   Texture2D           g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture, DescriptorSet_Material)   SamplerState        g_colourSampler : register(s0);
#endif

float4 main(VS_TO_FS Input) : SV_TARGET
{
    return g_colourTexture.Sample(g_colourSampler, Input.uv);
}
