cbuffer cbPerObjectGeneric : register(b1)
{
    matrix        g_mWorldViewProjection    : packoffset(c0);
    matrix        g_mWorld                  : packoffset(c4); // previous is matrix, so c offset is 4
    matrix        g_mWorldView              : packoffset(c8);
};

cbuffer cbData : register(b4)
{
    float       g_scale;
};

Texture2D    g_heightTexture : register(t0);
SamplerState g_heightSampler : register(s0);

struct VertexIn
{
    float3      pos     : POSITION;
    float2      uv      : TEXCOORD0;
};

struct VertexOut
{
    float4      pos     : SV_POSITION;
    float       height  : TEXCOORD0;
};

VertexOut main( VertexIn Input )
{
    VertexOut Output;

    float height = g_heightTexture.SampleLevel(g_heightSampler, Input.uv, 0).r;

    Input.pos.y = height * g_scale;

    Output.pos = float4(Input.pos, 1);
    Output.pos = mul(Output.pos, g_mWorldViewProjection);

    float maxHeight = (float)146 / (float)255;
    Output.height = height / maxHeight;

    return Output;
}
