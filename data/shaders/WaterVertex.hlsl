cbuffer cbPerObjectGeneric : register(b1)
{
    matrix        g_mWorldViewProjection    : packoffset(c0);
    matrix        g_mWorld                  : packoffset(c4); // previous is matrix, so c offset is 4
    matrix        g_mWorldView              : packoffset(c8);
};

cbuffer cbData : register(b4)
{
    float       g_seaLevel;
    float       g_amplitude;
    float       g_frequency;
    float       g_time;
    float       g_tiling;
    float       g_roughnessBoost;
};

Texture2D    g_roughnessTexture : register(t0);
SamplerState g_roughnessSampler : register(s0);

struct VertexIn
{
    float3      pos     : POSITION;
    float2      uv      : TEXCOORD0;
};

struct VertexOut
{
    float4      pos     : SV_POSITION;
    float2      uv      : TEXCOORD0;
};

VertexOut main( VertexIn input )
{
    VertexOut output;

    float roughness = g_roughnessTexture.SampleLevel(g_roughnessSampler, input.uv, 0).r + g_roughnessBoost;

    float frequency = g_frequency * roughness;
    float amplitude = g_amplitude * roughness;

    input.pos.y += g_seaLevel;
    input.pos.y += sin((input.pos.x + input.pos.z + g_time) * frequency) * amplitude;

    output.pos = float4(input.pos, 1);
    output.pos = mul(output.pos, g_mWorldViewProjection);

    output.uv = input.uv * g_tiling;

	return output;
}
