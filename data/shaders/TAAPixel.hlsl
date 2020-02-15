#include "VulkanSemantics.hlsl"
#include "VulkanBindings.hlsl"
#include "CopyShared.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   Texture2D           g_currFrameTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   SamplerState        g_currFrameSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   Texture2D           g_prevFrameTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   SamplerState        g_prevFrameSampler : register(s1);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material)   Texture2D           g_velocityTexture : register(t2);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material)   SamplerState        g_velocitySampler : register(s2);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
{
    float g_maxDist;
}

float4 main(VS_TO_FS Input) : SV_TARGET
{
    float2 vel = g_velocityTexture.Sample(g_velocitySampler, Input.uv).xy;
    // get 1d magnitude
    float dist = dot(vel, vel);
    // clamp at maxDist
    dist = min(dist, g_maxDist);
    dist /= g_maxDist;

    // by default we want to alpha 50/50 between samples
    float alpha = 0.5f;
    // then bias it towards 'curr' when we get a lot of motion
    alpha *= (1.0f - dist);

#if 1
    float4 prev = g_prevFrameTexture.Sample(g_prevFrameSampler, Input.uv);
    float4 curr = g_currFrameTexture.Sample(g_currFrameSampler, Input.uv);

    float4 colour = 
        curr * (1.0f - alpha) +
        prev * alpha;

    colour.b = dist;

    return colour;
#else
    //return float4(vel, 0, 1);
    return float4(alpha, alpha, alpha, 0);
#endif
}
