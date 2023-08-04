#include "CommonPixel.hlsl"
#include "CopyShared.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   Texture2D    g_depthTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   SamplerState g_depthSampler : register(s0);

float4 main(VS_TO_FS input) : SV_TARGET
{
    float depthNDC = g_depthTexture.Sample(g_depthSampler, input.uv).r;

#if 0
    float linearDepth = GetLinearDepth(depthNDC);
    linearDepth /= g_zFar;
#elif 0
    float zNear = 0.01f;
    float zFar = 1000.0f;
    float linearDepth = (2.0 * zFar) / (zFar + zNear - depthNDC * (zFar - zNear));
    linearDepth /= zFar;
#else
    float linearDepth = (2.0 * g_zFar) / (g_zFar + g_zNear - depthNDC * (g_zFar - g_zNear));
    linearDepth /= g_zFar;
#endif


	return float4(linearDepth, linearDepth, linearDepth, 0);
}