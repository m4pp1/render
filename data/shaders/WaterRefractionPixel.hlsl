#include "Lighting.hlsl"
#include "WaterCommon.hlsli"

cbuffer cbData : register(b4)
{
    float3      g_colourMul;
    float       g_padding;
    float4      g_specular;
    float       g_inlandLumBoost;
    float2      g_oneOverScreenSize;
    float       g_refractScale;
    float       g_distScaleDiv;
};

struct PixelOut
{
    float4 colour : SV_TARGET0;
    float4 normal : SV_TARGET1;
};

Texture2D    g_waterColourTexture : register(t0);
SamplerState g_waterColourSampler : register(s0);

Texture2D    g_depthTexture : register(t1);
SamplerState g_depthSampler : register(s1);

PixelOut main(WaterVertexToPixel input)
{
    input.normal = normalize(input.normal);

    float4 screenPos = input.pos;
    screenPos.xy *= g_oneOverScreenSize;

    // calculate blend
    float terrainDepth = g_depthTexture.Sample(g_depthSampler, screenPos.xy).r;
    float waterDepth = input.posView.z;
    float distScale = terrainDepth - waterDepth;
    distScale = saturate(distScale / g_distScaleDiv);

    // refraction
    float2 proj = screenPos.xy;
    float2 refract = (input.normal.xz * g_oneOverScreenSize) * g_refractScale * distScale;
    float2 refractPos = proj + refract;

    // colour and lighting
    float4 water = g_waterColourTexture.Sample(g_waterColourSampler, input.uv) * float4(g_colourMul, 1);

    float3 refractColour = ApplyLighting(
        input.posView.xyz,
        input.normal,
        water.rgb,
        g_specular.rgb,
        g_specular.a);

    PixelOut output;
    output.colour = float4(refractColour, distScale);
    output.normal = float4(input.normal, 1); // force alpha to 1 as we're blending

    return output;
}