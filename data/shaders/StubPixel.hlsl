#include "VulkanSemantics.hlsl"
#include "VulkanBindings.hlsl"
#include "StubShared.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture, DescriptorSet_Material)   Texture2D           g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture, DescriptorSet_Material)   SamplerState        g_colourSampler : register(s0);

float4 main(VS_TO_FS Input) : SV_TARGET
{
    return g_colourTexture.Sample(g_colourSampler, Input.uv);
    //return float4(Input.uv.x, Input.uv.y,  0, 1);
}
