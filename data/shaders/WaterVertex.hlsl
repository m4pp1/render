#include "LandscapeVertex.hlsl"

cbuffer cbPerObjectGeneric : register(b1)
{
    matrix        g_mWorldViewProjection    : packoffset(c0);
    matrix        g_mWorld                  : packoffset(c4); // previous is matrix, so c offset is 4 (floats)
    matrix        g_mWorldView              : packoffset(c8);
};

static const int NumWaterLayer = 2;

cbuffer cbData : register(b4)
{
    float4      g_waterVars[NumWaterLayer]; // any array is padded as if it's a float4, so we might as well use float4

    float       g_seaLevel;
    float       g_amplitude;
    float       g_time;
    float       g_tiling;
    float       g_roughnessBoost;
    float2      g_pixelSize;
    float       g_waterNormalY;
};

cbuffer cbReflection : register(b6) // VertexConstantBufferID_Reflection
{
    matrix      g_reflectionMatrix;
}

struct VertexIn
{
    float3      pos     : POSITION;
    float2      uv      : TEXCOORD0;
};

struct VertexOut
{
    float4      pos     : SV_POSITION;
    float3      normal  : NORMAL;
    float2      uv      : TEXCOORD0;
    float4      posView : TEXCOORD1;
    float       inland  : TEXCOORD2;
    float4      reflPosView : TEXCOORD3;
};

float3 SampleLayer(float2 uv)
{
    float3 texNormal = g_waterTexture.SampleLevel(g_waterSampler, uv, 0).rgb;
    texNormal.rg = (texNormal.rg * 2.0f) - 1.0f;

    float3 normal;
    normal.x = texNormal.r;
    normal.y = 0;
    normal.z = texNormal.g;

    return normal;
}

float3 Sample(float2 baseUV)
{
    float3 normal = float3(0, 0, 0);
    float roughness = saturate(g_roughnessTexture.SampleLevel(g_roughnessSampler, baseUV, 0).r +g_roughnessBoost);

    for (int i = 0; i < NumWaterLayer; ++i)
    {
        float tile  = g_waterVars[i].x;
        float ampl  = g_waterVars[i].y * roughness;
        float speed = g_waterVars[i].z;

        float2 uv = baseUV * tile + (g_time * speed);
        float3 n = SampleLayer(uv);

        normal += n * ampl * (1.0f / (float)NumWaterLayer);
    }

    normal.y = g_waterNormalY;
    normal = normalize(normal);

    return normal;
}

VertexOut main( VertexIn input )
{
    VertexOut output;

    // position for wave
    float2 uv = input.uv;
    float3 normal = Sample(uv);

    float4 pos = float4(input.pos, 1);
    pos.y = g_seaLevel;
    pos.y += (1.0f - normal.y) * g_amplitude;

    output.pos = mul(pos, g_mWorldViewProjection);
    output.posView = mul(pos, g_mWorldView);

    //
    output.reflPosView = mul(pos, g_reflectionMatrix);

    //
    output.normal = mul(normal, (float3x3)g_mWorldView);

    // uv
    output.uv = input.uv * g_tiling;

    // opacity
    //float groundHeight = SampleGround(input.uv);
    //output.opacity = saturate((pos.y - groundHeight) / g_opacityControl + g_opacityBoost);

    // inland
    output.inland = 1.0f - g_roughnessTexture.SampleLevel(g_roughnessSampler, input.uv, 0).r;

    //
    return output;
}
