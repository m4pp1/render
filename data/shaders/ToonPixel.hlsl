#include "Lighting.hlsl"

Texture2D    g_lightingTexture : register(t0);
SamplerState g_lightingSampler : register(s0);

Texture2D    g_diffuseTexture : register(t1);
SamplerState g_diffuseSampler : register(s1);

Texture2D    g_normalTexture : register(t2);
SamplerState g_normalSampler : register(s2);

Texture2D    g_depthTexture : register(t3);
SamplerState g_depthSampler : register(s3);

Texture2D    g_toonLumTexture : register(t4);
SamplerState g_toonLumSampler : register(s4);

cbuffer cbEffect : register(b4)
{
    float2  g_pixelSize;
    float   g_normalMult;
    float   g_depthMult;
    float   g_outlineThreshold;
};

struct PS_INPUT
{
    float4  pos : SV_POSITION;
    float2  uv : TEXCOORD0;
};

static const float2 delta[8] =
{
    float2(-1,1),float2(1,-1),float2(-1,1),float2(1,1),
    float2(-1,0),float2(1,0),float2(0,-1),float2(0,1)
};

float neighbourSampleRGB(Texture2D tex, SamplerState samp, float2 uv)
{
    // sample centre
    float3 centre = tex.Sample(samp, uv).xyz;
    float factor = 0;

    // sample 4 neighbours (these could be non-dependant reads)
    for (int i = 0; i < 4; i++)
    {
        float3 t = UnpackNormal(tex.Sample(samp, uv + delta[i] * g_pixelSize).xyz);
        t -= centre;
        factor += dot(t, t);
    }

    return factor;
}

float depthSample(Texture2D tex, SamplerState samp, float2 uv)
{
    float depthNDC = tex.Sample(samp, uv).x;
    float depthLinear = GetLinearDepth(depthNDC);

    return depthLinear;
}

float neighbourSampleR(Texture2D tex, SamplerState samp, float2 uv)
{
    // sample centre
    float centre = depthSample(tex, samp, uv);
    float factor = 0;

    // sample 4 neighbours (these could be non-dependant reads)
    for (int i = 0; i < 4; i++)
    {
        float t = depthSample(tex, samp, uv + delta[i] * g_pixelSize);
        t -= centre;
        factor += dot(t, t);
    }

    return factor;
}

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

    // outline

    float factor = 0;
    factor += neighbourSampleRGB(g_normalTexture, g_normalSampler, Input.uv) * g_normalMult;
    factor += neighbourSampleR(g_depthTexture, g_depthSampler, Input.uv) * g_depthMult;

    if (factor > g_outlineThreshold)
        colour = float3(0, 0, 0); // 1,1,1 also looks okay, but obviously blooms

    return float4(colour, 1);
}
