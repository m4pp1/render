#include "VulkanBindings.hlsl"
#include "VulkanSemantics.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
{
    float3      mask        : packoffset(c0);
    float       multiplier  : packoffset(c0.w);
};

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  Texture2D    g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  SamplerState g_colourSampler : register(s0);

struct PS_INPUT
{
    float4  pos : SV_POSITION;
    VK_LOCATION(1) float2  uv0 : TEXCOORD0;
    VK_LOCATION(2) float2  uv1 : TEXCOORD1;
    VK_LOCATION(3) float2  uv2 : TEXCOORD2;
    VK_LOCATION(4) float2  uv3 : TEXCOORD3;
    VK_LOCATION(5) float2  uv4 : TEXCOORD4;
    VK_LOCATION(6) float2  uv5 : TEXCOORD5;
    VK_LOCATION(7) float2  uv6 : TEXCOORD6;
};

float4 main(PS_INPUT Input) : SV_TARGET
{
    float4 output = float4(0, 0, 0, 1);
    float3 colour;
    
    // we can use these to adjust the bloom falloff
    float l = 0.2f;
    float m = 0.5f;
    float h = 0.9f;

    // nb. dot() vaguely approximates thresholding
#if 0//def YAY_VULKAN << tbh this code doesn't oversaturate as much, dot(v,v) can exceed as it's (dR*dR)+(dG*dG)+(dB*dB) each channel can produce '1' giving an output of 3
    float3 lum = float3(0.3f, 0.59f, 0.11f);
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv0).rgb; output.rgb += dot(colour, lum) * l;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv1).rgb; output.rgb += dot(colour, lum) * m;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv2).rgb; output.rgb += dot(colour, lum) * h;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv3).rgb; output.rgb += dot(colour, lum) * 1.0f;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv4).rgb; output.rgb += dot(colour, lum) * h;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv5).rgb; output.rgb += dot(colour, lum) * m;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv6).rgb; output.rgb += dot(colour, lum) * l;
#else
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv0).rgb * mask; output.rgb += dot(colour, colour) * l;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv1).rgb * mask; output.rgb += dot(colour, colour) * m;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv2).rgb * mask; output.rgb += dot(colour, colour) * h;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv3).rgb * mask; output.rgb += dot(colour, colour) * 1.0f;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv4).rgb * mask; output.rgb += dot(colour, colour) * h;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv5).rgb * mask; output.rgb += dot(colour, colour) * m;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv6).rgb * mask; output.rgb += dot(colour, colour) * l;
#endif

    output *= 1.0f / (((h + m + l) * 2.0f) + 1.0f); // we could optimise this out by reducing the l/m/h scales
    output *= multiplier;
    //output = saturate(output);

    //output.r = g_colourTexture.Sample(g_colourSampler, Input.uv3).r; // debug (but makes interesting artifacts)

    return output;
}
