#include "Lighting.hlsl"
#include "VulkanBindings.hlsl"
#include "VulkanSemantics.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   Texture2D    g_depthTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   SamplerState g_depthSampler : register(s0);

struct PS_INPUT
{
    VK_LOCATION(0) float4  pos : SV_POSITION;
    VK_LOCATION(1) float2  uv  : TEXCOORD0;
};

float4 main(PS_INPUT input) : SV_TARGET
{
    float depthNDC = g_depthTexture.Sample(g_depthSampler, input.uv).r;
    float linearDepth = GetLinearDepth(depthNDC);

	return float4(linearDepth, 0, 0, 0);
}