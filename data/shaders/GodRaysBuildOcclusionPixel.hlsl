#include "VulkanSemantics.hlsl"
#include "VulkanBindings.hlsl"
#include "GodRaysBuildOcclusionShared.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   Texture2D           g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   SamplerState        g_colourSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   Texture2D<uint4>    g_maskTexture : register(t1); // reading as a float, we always get 0 (rdoc also shows S=0x00)
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   SamplerState        g_maskSampler : register(s1);

float4 main(VS_TO_FS Input) : SV_TARGET
{
    uint mask = g_maskTexture.Sample(g_maskSampler, Input.uvScreen).r;

    if (mask == 0) // weird, but what we want
        return g_colourTexture.Sample(g_colourSampler, Input.uvGlow);
    else
        return float4(0,0,0,0);
}
