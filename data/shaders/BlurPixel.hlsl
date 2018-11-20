#include "VulkanBindings.hlsl"
#include "VulkanSemantics.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
{
    float      multiplier : packoffset(c0);
};

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  Texture2D    g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  SamplerState g_colourSampler : register(s0);

struct PS_INPUT
{
    float4  pos : SV_POSITION;
    float2  uv0 : TEXCOORD0;
    float2  uv1 : TEXCOORD1;
    float2  uv2 : TEXCOORD2;
    float2  uv3 : TEXCOORD3;
    float2  uv4 : TEXCOORD4;
    float2  uv5 : TEXCOORD5;
    float2  uv6 : TEXCOORD6;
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
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv0).rgb; output.rgb += dot(colour, colour) * l;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv1).rgb; output.rgb += dot(colour, colour) * m;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv2).rgb; output.rgb += dot(colour, colour) * h;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv3).rgb; output.rgb += dot(colour, colour) * 1.0f;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv4).rgb; output.rgb += dot(colour, colour) * h;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv5).rgb; output.rgb += dot(colour, colour) * m;
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv6).rgb; output.rgb += dot(colour, colour) * l;

    output *= 1.0f / (((h + m + l) * 2.0f) + 1.0f);
    output *= multiplier;

    //output.r = g_colourTexture.Sample(g_colourSampler, Input.uv3).r; // debug (but makes interesting artifacts)

    return output;
}
