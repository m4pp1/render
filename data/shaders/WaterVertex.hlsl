#include "LandscapeVertex.hlsl"

#define WATER_TEXTURE

cbuffer cbPerObjectGeneric : register(b1)
{
    matrix        g_mWorldViewProjection    : packoffset(c0);
    matrix        g_mWorld                  : packoffset(c4); // previous is matrix, so c offset is 4
    matrix        g_mWorldView              : packoffset(c8);
};

static const int NumWaterLayer = 2;

cbuffer cbData : register(b4)
{
    float       g_seaLevel;
    float       g_amplitude;
    float       g_frequency;
    float       g_roughFrequency;

    float       g_roughAmplitude;
    float       g_time;
    float       g_tiling;
    float       g_roughnessBoost;

    float       g_opacityControl;
    float       g_opacityBoost;
    float2      g_pixelSize;

    float4      g_waterVars[NumWaterLayer]; // any array is padded as if it's a float4, so we might as well use float4
    float       g_waterSpeed;
    float       g_waterNormalY;
};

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
    float       opacity : TEXCOORD1;
    float4      posView : TEXCOORD2;
    float       inland  : TEXCOORD3;
};

float sine(float f)
{
    float pi = 3.1415f;
    return sin(fmod(f, 2.0 * pi)); // sine seems to get less precise as time goes on, so apply a modulus
}

#ifdef WATER_TEXTURE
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

    for (int i = 0; i < NumWaterLayer; ++i)
    {
        float tile  = g_waterVars[i].x;
        float ampl  = g_waterVars[i].y;
        float speed = g_waterVars[i].z;

        float2 uv = baseUV * tile + (g_time * speed);
        float3 n = SampleLayer(uv);

        normal += n * ampl * (1.0f / (float)NumWaterLayer);
    }

    normal.y = g_waterNormalY;
    normal = normalize(normal);

    return normal;
}
#else
float Sample(float2 uv)
{
    // accidental emergent design: as the 'roughness' falls off over the coastal area, 
    // this causes frequency to vary in such a way as to appear to create high frequency waves approaching the coast

    float roughness = g_roughnessTexture.SampleLevel(g_roughnessSampler, uv, 0).r;// +g_roughnessBoost;

    float frequency = g_frequency * (roughness * g_roughFrequency + (1.0f - g_roughFrequency));
    float amplitude = g_amplitude * (roughness * g_roughAmplitude + (1.0f - g_roughAmplitude));

    float y = g_seaLevel;

    y += sine((uv.x + uv.y + g_time) * frequency) * amplitude;

    return y;
}

float3 GetNormal(float2 uv)
{
    float2 offsets[4] =
    {
        float2(-1, 0),
        float2( 1, 0),
        float2( 0, 1),
        float2( 0,-1)
    };

    float heightT = Sample(uv + offsets[0] * g_pixelSize).r;
    float heightB = Sample(uv + offsets[1] * g_pixelSize).r;
    float heightL = Sample(uv + offsets[2] * g_pixelSize).r;
    float heightR = Sample(uv + offsets[3] * g_pixelSize).r;

    float3 normal;
    normal.x = (heightR - heightL);
    normal.z = (heightB - heightT);
    normal.y = 1.0f - sqrt((normal.x*normal.x) + (normal.z * normal.z));
    normal = normalize(normal);

    return normal;
}
#endif

VertexOut main( VertexIn input )
{
    VertexOut output;

    // position for wave
#ifdef WATER_TEXTURE
    float2 uv = input.uv;
    //float scaledTime = g_time * g_waterSpeed;
    //uv += float2(scaledTime, scaledTime);

    float3 normal = Sample(uv);

    input.pos.y = g_seaLevel;
    input.pos.y += (1.0f - normal.y) * g_amplitude;
#else
    input.pos.y = Sample(input.uv);
#endif

    output.pos = float4(input.pos, 1);
    output.pos = mul(output.pos, g_mWorldViewProjection);
    output.posView = mul(output.pos, g_mWorldView);

    //
#ifdef WATER_TEXTURE
    output.normal = normal;
#else
    output.normal = GetNormal(input.uv);
#endif
    output.normal = mul(output.normal, (float3x3)g_mWorldView);

    // uv
    output.uv = input.uv * g_tiling;

    // opacity
    float groundHeight = SampleGround(input.uv);
    
    output.opacity = saturate((input.pos.y - groundHeight) / g_opacityControl + g_opacityBoost);

    // inland
    output.inland = 1.0f - g_roughnessTexture.SampleLevel(g_roughnessSampler, input.uv, 0).r;

    //
    return output;
}
