#include "Lighting.hlsl"

Texture2D    g_lightingTexture : register(t0);
SamplerState g_lightingSampler : register(s0);

Texture2D    g_diffuseTexture : register(t1);
SamplerState g_diffuseSampler : register(s1);

Texture2D    g_toonLumTexture : register(t9);
SamplerState g_toonLumSampler : register(s9);

cbuffer cbEffect : register(b4)
{
};

struct PS_INPUT
{
    float4  pos : SV_POSITION;
    float2  uv : TEXCOORD0;
};

static const float3 LUM_CONVERT = float3(0.299f, 0.587f, 0.114f);

float toon(float lumIn)
{
    return g_toonLumTexture.Sample(g_toonLumSampler, float2(lumIn, 0)).r;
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

    lum = toon(lum);

    colour = difColour * lum;

    return float4(colour, 1);
}
