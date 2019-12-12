// water pass 2: reflection
// - also renders to water pass output texture
// - additive blend
// - samples from reflectionScene (the full scene render from the reflected camera)

#include "CommonPixel.hlsl"
#include "WaterShared.hlsl"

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

// nb. rendererd to refractTarget with additive blending
float4 main(WaterVertexToPixel input) : SV_TARGET
{
    // reflection
    // sample input reflection texture at reflected input position (ie. input position transformed by g_reflectionMatrix)
    float2 reflectedUV;
    reflectedUV.x = (( input.reflPosView.x / input.reflPosView.w) * 0.5f) + 0.5f;
    reflectedUV.y = ((-input.reflPosView.y / input.reflPosView.w) * 0.5f) + 0.5f;
    float3 reflectColour = g_reflectionTexture.Sample(g_reflectionSampler, reflectedUV).rgb;

    // blend in reflection from fresnel
    // - reflected scene geometry (including sky) is more opaque as we look along the water's surface
    //   and less opaque (showing the sea bed) when we are looking directly down
    // - fresnel controls falloff
    // very vaguely similar to 19.4 in https://developer.nvidia.com/gpugems/GPUGems2/gpugems2_chapter19.html
    float3 vertexToEye = normalize(-input.posView.xyz); // double negative [copied from SimplePixel.hlsl]. note: inner -ve is because it's eye_object - posView, but eye_object is at 0,0,0
    float NdotL = max(dot(vertexToEye, input.normal), 0); // input normal is already view space
    float fresnel = Fresnel(NdotL, g_fresnelBias, g_fresnelPower) * g_reflectScale;

    //add:return float4(reflectColour * fresnel, 0);
    return float4(reflectColour, fresnel);
}