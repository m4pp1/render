cbuffer cbData : register(b5)
{
    float       g_underSeaThreshold;
};

Texture2D    g_heightTexture : register(t0);
SamplerState g_heightSampler : register(s0);

Texture2D    g_roughnessTexture : register(t1);
SamplerState g_roughnessSampler : register(s1);

Texture2D    g_waterTexture : register(t2);
SamplerState g_waterSampler : register(s2);

float SampleGround(float2 uv)
{
    float height = g_heightTexture.SampleLevel(g_heightSampler, uv, 0).r;

#if 0
    float seaMask = g_roughnessTexture.SampleLevel(g_roughnessSampler, uv, 0).r;
    float floor = g_underSeaThreshold;
    if (height < floor && seaMask > 0)
    {
        float a = height / floor;
        height -= a * a;
    }
#endif

    return height;
}
