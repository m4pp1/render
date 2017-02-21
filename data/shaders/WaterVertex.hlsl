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
    float       g_opacityControl;
    float       g_opacityBoost;
};

Texture2D    g_roughnessTexture : register(t0);
SamplerState g_roughnessSampler : register(s0);

Texture2D    g_heightTexture : register(t1);
SamplerState g_heightSampler : register(s1);

struct VertexIn
{
    float3      pos     : POSITION;
    float2      uv      : TEXCOORD0;
};

struct VertexOut
{
    float4      pos     : SV_POSITION;
    float2      uv      : TEXCOORD0;
    float       opacity : TEXCOORD1;
};

VertexOut main( VertexIn input )
{
    VertexOut output;

    // position for wave
    float roughness = g_roughnessTexture.SampleLevel(g_roughnessSampler, input.uv, 0).r + g_roughnessBoost;

    float frequency = g_frequency * roughness;
    float amplitude = g_amplitude * roughness;

    input.pos.y += g_seaLevel;
    input.pos.y += sin((input.pos.x + input.pos.z + g_time) * frequency) * amplitude;

    output.pos = float4(input.pos, 1);
    output.pos = mul(output.pos, g_mWorldViewProjection);

    // uv
    output.uv = input.uv * g_tiling;

    // opacity
    float groundHeight = g_heightTexture.SampleLevel(g_heightSampler, input.uv, 0).r;
    float maxHeight = (float)146 / (float)255;
    groundHeight = groundHeight / maxHeight;

    output.opacity = saturate((input.pos.y - groundHeight) / g_opacityControl + g_opacityBoost);

    //
    return output;
}
