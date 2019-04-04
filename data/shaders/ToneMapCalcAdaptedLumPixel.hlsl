#include "VulkanBindings.hlsl"
#include "VulkanSemantics.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  Texture2D    g_currTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  SamplerState g_currSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)  Texture2D    g_lastTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)  SamplerState g_lastSampler : register(s1);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
{
    float       g_fDT;
    float       g_tau;
};

float4 main() : SV_TARGET
{
#if 0 // buffers are single channel luminance (TODO)
    float fCurrLum = g_currTexture.Sample(g_currSampler, float2(0.5f, 0.5f)).r;
    float fLastLum = g_lastTexture.Sample(g_lastSampler, float2(0.5f, 0.5f)).r;

    // Adapt the luminance using Pattanaik's technique 
    const float fTau = 0.5f;
    float fAdaptedLum = fLastLum + (fCurrLum - fLastLum) * (1 - exp(-g_fDT * fTau));

    return float4(fAdaptedLum, fAdaptedLum, fAdaptedLum, 1.0f);
#else // buffers are rgba
    static const float3 LUM_CONVERT = float3(0.299f, 0.587f, 0.114f);

    float3 fCurrColour = g_currTexture.Sample(g_currSampler, float2(0.5f, 0.5f)).rgb;
    float3 fLastColour = g_lastTexture.Sample(g_lastSampler, float2(0.5f, 0.5f)).rgb;

    // Adapt the luminance using Pattanaik's technique 
    const float fTau = g_tau;//0.5f;
    float3 fAdaptedLum = fLastColour + (fCurrColour - fLastColour) * (1 - exp(-g_fDT * fTau));

    return float4(fAdaptedLum, 1.0f);
#endif
}
