#include "CommonPixel.hlsl"
#include "CopyShared.hlsl"

//VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
//{
//    float       zNear;
//    float       zFar;
//};

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   Texture2D    g_depthTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   SamplerState g_depthSampler : register(s0);

float4 main(VS_TO_FS input) : SV_TARGET
{
    float depthNDC = g_depthTexture.Sample(g_depthSampler, input.uv).r;
    //float linearDepth = GetLinearDepth(depthNDC);

#if 1
float zNear = 1.8f;
float zFar = 1000.0f;
float linearDepth = (2.0 * zFar) / (zFar + zNear - depthNDC * (zFar - zNear));
linearDepth /= zFar;
#else
float  linearDepth = 1.0f / depthNDC;
#endif

	return float4(linearDepth, linearDepth, linearDepth, 0);
}