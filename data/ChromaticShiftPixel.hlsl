Texture2D    g_colourTexture : register(t0);
SamplerState g_colourSampler : register(s0);

struct PS_INPUT
{
    float4  pos : SV_POSITION;
    float2  uvR : TEXCOORD0;
    float2  uvG : TEXCOORD1;
    float2  uvB : TEXCOORD2;
};

float4 main(PS_INPUT Input) : SV_TARGET
{
    float3 colour;

    colour.r = g_colourTexture.Sample(g_colourSampler, Input.uvR).r;
    colour.g = g_colourTexture.Sample(g_colourSampler, Input.uvG).g;
    colour.b = g_colourTexture.Sample(g_colourSampler, Input.uvB).b;

    return float4(colour, 1);
}
