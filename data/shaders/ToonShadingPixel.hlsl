#include "VulkanBindings.hlsl"
#include "VulkanSemantics.hlsl"
#include "Lighting.hlsl" // why?

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  Texture2D    g_lightingTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  SamplerState g_lightingSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)  Texture2D    g_diffuseTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)  SamplerState g_diffuseSampler : register(s1);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material)  Texture2D    g_toonLumTexture : register(t2); // originally t9, can't remember why :S
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material)  SamplerState g_toonLumSampler : register(s2); // originally s9, can't remember why :S

//VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
//{
//};

// TODO: this structure is also used in ToneMapPixel.hlsl, GodRaysPixel.hlsl, ToonOutlinePixel.hlsl. reuse it!
struct PS_INPUT
{
    VK_LOCATION(0) float4  pos : SV_POSITION;
    VK_LOCATION(1) float2  uv  : TEXCOORD0;
};

static const float3 LUM_CONVERT = float3(0.299f, 0.587f, 0.114f);

float toon(float lumIn)
{
    //lumIn = saturate(lumIn);
    return g_toonLumTexture.SampleLevel(g_toonLumSampler, float2(lumIn, 0), 0).r;
}

float4 main(PS_INPUT Input) : SV_TARGET
{
    float3 colour;

    // main toon shading

    float3 litColour = g_lightingTexture.Sample(g_lightingSampler, Input.uv).rgb;
    float3 difColour = g_diffuseTexture.Sample(g_diffuseSampler, Input.uv).rgb;
    float litLum = dot(litColour, LUM_CONVERT);
    float difLum = dot(difColour, LUM_CONVERT);
    float lum = litLum / difLum;

#if 1
    lum = toon(lum);

    colour = difColour * lum;
#else // debugs
    lum = Input.uv.x;
    lum = toon(lum);
    colour.rgb = float3(lum, 0, 0);
#endif

    return float4(colour, 1);
}
