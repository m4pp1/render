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
};

Texture2D    g_colourTexture : register(t0);
SamplerState g_colourSampler : register(s0);

float4 main(PixelIn input) : SV_TARGET
{
    input.normal = normalize(input.normal);

    float4 diffuse = g_colourTexture.Sample(g_colourSampler, input.uv);
    diffuse.rgb *= g_colourMul;
    diffuse.a = input.opacity;

    float3 colour = ApplyLighting(
        input.posView.xyz,
        input.normal,
        diffuse.rgb,
        g_specular.rgb,
        g_specular.a);

    colour.rgb += diffuse.rgb * (g_inlandLumBoost * input.inland);

    return float4(colour, diffuse.a);
}
