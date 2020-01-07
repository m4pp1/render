#include "CommonPixel.hlsl"
#include "CopyShared.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   Texture2D    g_depthTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   SamplerState g_depthSampler : register(s0);

float4 main(VS_TO_FS input) : SV_TARGET
{
    float depthNDC = g_depthTexture.Sample(g_depthSampler, input.uv).r;
    float linearDepth = GetLinearDepth(depthNDC);

	return float4(linearDepth, 0, 0, 0);
}