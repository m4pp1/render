#ifdef COPY_RRR // annoyingly, this seems to be necessary
Texture2D<float>    g_colourTexture : register(t0);
#else
Texture2D           g_colourTexture : register(t0);
#endif

SamplerState g_colourSampler : register(s0);

struct PS_INPUT
{
    float4  pos : SV_POSITION;
    float2  uv  : TEXCOORD0;
};

float4 main(PS_INPUT Input) : SV_TARGET
{
    return g_colourTexture.Sample(g_colourSampler, Input.uv);
}
