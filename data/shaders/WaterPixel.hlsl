#include "Lighting.hlsl"

cbuffer cbData : register(b4)
{
    float3      g_colourMul;
    float       g_padding;
    float4      g_specular;
    float       g_inlandLumBoost;
    float2      g_oneOverScreenSize;
    float       g_refractScale;
    float       g_distScaleDiv;
    float       g_fresnelScale;
    float       g_fresnelBias;
    float       g_fresnelPower;
};

struct PixelIn
{
    float4      pos     : SV_POSITION;
    float3      normal  : NORMAL;
    float2      uv      : TEXCOORD0;
    float4      posView : TEXCOORD1;
    float       inland  : TEXCOORD2;
    float4      reflPosView : TEXCOORD3;
};

struct PixelOut
{
    float4 colour : SV_TARGET0;
    float4 normal : SV_TARGET1;
};

Texture2D    g_waterColourTexture : register(t0);
SamplerState g_waterColourSampler : register(s0);

Texture2D    g_backgroundTexture : register(t1);
SamplerState g_backgroundSampler : register(s1);

Texture2D    g_depthTexture : register(t2);
SamplerState g_depthSampler : register(s2);

Texture2D    g_reflectionTexture : register(t3);
SamplerState g_reflectionSampler : register(s3);

half Fresnel(half NdotL, half fresnelBias, half fresnelPow)
{
    half facing = (1.0 - NdotL);

    return max(fresnelBias +
        (1.0 - fresnelBias) * pow(facing, fresnelPow), 0.0);
}

PixelOut main(PixelIn input)
{
    PixelOut output;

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

    float4 background = g_backgroundTexture.Sample(g_backgroundSampler, refractPos);
    float4 water = g_waterColourTexture.Sample(g_waterColourSampler, input.uv) * float4(g_colourMul, 1);

    float4 diffuse;
    diffuse.rgb = (background.rgb * (1.0f - distScale)) + (water.rgb * distScale);
    diffuse.a = 1.0f;

    float3 refractColour = ApplyLighting(
        input.posView.xyz,
        input.normal,
        diffuse.rgb,
        g_specular.rgb,
        g_specular.a);

    // reflection
    float2 reflectedUV;
    reflectedUV.x = (( input.reflPosView.x / input.reflPosView.w) * 0.5f) + 0.5f;
    reflectedUV.y = ((-input.reflPosView.y / input.reflPosView.w) * 0.5f) + 0.5f;
    float3 reflectColour = g_reflectionTexture.Sample(g_reflectionSampler, reflectedUV).rgb;

    // blend in reflection from fresnel
    float3 vertexToEye = normalize(-input.posView.xyz); // double negative [copied from SimplePixel.hlsl]. note: inner -ve is because it's eye_object - posView, but eye_object is at 0,0,0
    float NdotL = max(dot(vertexToEye, input.normal), 0); // input normal is already view space
    float facing = (1.0f - NdotL);
    float fresnel = Fresnel(NdotL, g_fresnelBias, g_fresnelPower) * g_fresnelScale;

    output.colour.rgb = refractColour + (reflectColour * fresnel);
    //output.colour.rgb = fresnel;
    output.colour.a = 1;
    output.normal = float4(input.normal, 1);

    return output;
}
