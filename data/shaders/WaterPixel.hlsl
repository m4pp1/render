#include "Lighting.hlsl"

cbuffer cbData : register(b4)
{
    float3      g_colourMul;
    float       g_padding;
    float4      g_specular;
    float       g_inlandLumBoost;
};

struct PixelIn
{
    float4      pos     : SV_POSITION;
    float3      normal  : NORMAL;
    float2      uv      : TEXCOORD0;
    float       opacity : TEXCOORD1;
    float4      posView : TEXCOORD2;
    float       inland  : TEXCOORD3;
    float3      normalProj : TEXCOORD4;
};

Texture2D    g_waterColourTexture : register(t0);
SamplerState g_waterColourSampler : register(s0);

Texture2D    g_colourTexture : register(t1);
SamplerState g_colourSampler : register(s1);

float4 main(PixelIn input) : SV_TARGET
{
    input.normal = normalize(input.normal);

#if 1
    float2 screenSize = float2(1024, 768);

    float4 screenPos = input.pos;
    screenPos.xy /= screenSize;


    float2 proj = screenPos.xy;
    float2 refract = (input.normalProj.xz / screenSize);// *float2(0.075, 0.075f);
    float2 refractPos = proj + refract;

    float4 diffuse = g_colourTexture.Sample(g_colourSampler, refractPos);
    diffuse.rgb *= g_colourMul;
    diffuse.a = input.opacity;

    //diffuse.rg = (input.normal.xy * float2(0.5f, 0.5f)) + float2(0.5f, 0.5f);
    //diffuse.b = 0;

    //float3 colour = diffuse.rgb;
    float3 colour = ApplyLighting(
        input.posView.xyz,
        input.normal,
        diffuse.rgb,
        g_specular.rgb,
        g_specular.a);

#else
    float4 diffuse = g_waterColourTexture.Sample(g_waterColourSampler, input.uv);
    diffuse.rgb *= g_colourMul;
    diffuse.a = input.opacity;

    float3 colour = ApplyLighting(
        input.posView.xyz,
        input.normal,
        diffuse.rgb,
        g_specular.rgb,
        g_specular.a);

    colour.rgb += diffuse.rgb * (g_inlandLumBoost * input.inland);
#endif

    return float4(colour, diffuse.a);
}
