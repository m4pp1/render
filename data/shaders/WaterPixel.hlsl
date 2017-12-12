#include "Lighting.hlsl"

cbuffer cbData : register(b4)
{
    float3      g_colourMul;
    float       g_padding;
    float4      g_specular;
    float       g_inlandLumBoost;
    float2      g_oneOverScreenSize;
    float       g_refractScale;
    float       g_distScaleMul;
    float       g_distScaleAdd;
};

struct PixelIn
{
    float4      pos     : SV_POSITION;
    float3      normal  : NORMAL;
    float2      uv      : TEXCOORD0;
    float       opacity : TEXCOORD1;
    float4      posView : TEXCOORD2;
    float       inland  : TEXCOORD3;
};

Texture2D    g_waterColourTexture : register(t0);
SamplerState g_waterColourSampler : register(s0);

Texture2D    g_backgroundTexture : register(t1);
SamplerState g_backgroundSampler : register(s1);

float4 main(PixelIn input) : SV_TARGET
{
    input.normal = normalize(input.normal);

    float4 screenPos = input.pos;
    screenPos.xy *= g_oneOverScreenSize;

    float2 proj = screenPos.xy;
    float2 refract = (input.normal.xz * g_oneOverScreenSize) * g_refractScale;
    float2 refractPos = proj + refract;

#if 1
    float4 background = g_backgroundTexture.Sample(g_backgroundSampler, refractPos);
    float4 water = g_waterColourTexture.Sample(g_waterColourSampler, input.uv);

    float distScale = input.posView.w;
    distScale = saturate((distScale * g_distScaleMul) + g_distScaleAdd);

    float4 diffuse;
    diffuse.rgb = (background.rgb * (1.0f - distScale)) + (water * distScale);
    diffuse.a = 1.0f;

    float3 colour = ApplyLighting(
        input.posView.xyz,
        input.normal,
        diffuse.rgb,
        g_specular.rgb,
        g_specular.a);

    return float4(colour, diffuse.a);
#else
    return float4(input.normal.xyz, 1);
#endif
}
