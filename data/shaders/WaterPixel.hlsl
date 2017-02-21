cbuffer cbData : register(b4)
{
    float3      g_colourMul;
};

struct PixelIn
{
    float4      pos     : SV_POSITION;
    float2      uv      : TEXCOORD0;
    float       opacity : TEXCOORD1;
};

Texture2D    g_colourTexture : register(t0);
SamplerState g_colourSampler : register(s0);

float4 main(PixelIn input) : SV_TARGET
{
    float4 colour = g_colourTexture.Sample(g_colourSampler, input.uv);
    colour.rgb *= g_colourMul;
    colour.a = input.opacity;
    return colour;
}
