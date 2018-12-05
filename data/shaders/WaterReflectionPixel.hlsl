#include "WaterCommon.hlsli"
#include "VulkanBindings.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + 4, DescriptorSet_Material) cbuffer cbData : register(b4)
{
    float       g_reflectScale;
    float       g_fresnelBias;
    float       g_fresnelPower;
};

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   Texture2D    g_reflectionTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   SamplerState g_reflectionSampler : register(s0);

half Fresnel(half NdotL, half fresnelBias, half fresnelPow)
{
    half facing = (1.0 - NdotL);

    return max(fresnelBias +
        (1.0 - fresnelBias) * pow(facing, fresnelPow), 0.0);
}

float4 main(WaterVertexToPixel input) : SV_TARGET
{
    // reflection
    float2 reflectedUV;
    reflectedUV.x = ((input.reflPosView.x / input.reflPosView.w) * 0.5f) + 0.5f;
    reflectedUV.y = ((-input.reflPosView.y / input.reflPosView.w) * 0.5f) + 0.5f;
    float3 reflectColour = g_reflectionTexture.Sample(g_reflectionSampler, reflectedUV).rgb;

    // blend in reflection from fresnel
    float3 vertexToEye = normalize(-input.posView.xyz); // double negative [copied from SimplePixel.hlsl]. note: inner -ve is because it's eye_object - posView, but eye_object is at 0,0,0
    float NdotL = max(dot(vertexToEye, input.normal), 0); // input normal is already view space
    float facing = (1.0f - NdotL);
    float fresnel = Fresnel(NdotL, g_fresnelBias, g_fresnelPower) * g_reflectScale;

    return float4(reflectColour * fresnel, 0);
}