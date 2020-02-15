#include "VulkanSemantics.hlsl"
#include "VulkanBindings.hlsl"
#include "CopyShared.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   Texture2D           g_currFrameTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   SamplerState        g_currFrameSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   Texture2D           g_prevFrameTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   SamplerState        g_prevFrameSampler : register(s1);

float4 main(VS_TO_FS Input) : SV_TARGET
{
    float4 prev = g_prevFrameTexture.Sample(g_prevFrameSampler, Input.uv);
    float4 curr = g_currFrameTexture.Sample(g_currFrameSampler, Input.uv);

    return prev * 0.5f + curr * 0.5f;
}
