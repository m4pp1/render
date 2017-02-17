struct PixelIn
{
    float4      pos     : SV_POSITION;
    float       height  : TEXCOORD0;
};

Texture2D    g_colourTexture : register(t0);
SamplerState g_colourSampler : register(s0);

float4 main(PixelIn Input) : SV_TARGET
{
    return g_colourTexture.Sample(g_colourSampler, float2(Input.height, 0));
}
