cbuffer cbPerObjectGeneric : register(b1)
{
    matrix        g_mWorldViewProjection    : packoffset(c0);
    matrix        g_mWorld                  : packoffset(c4); // previous is matrix, so c offset is 4
    matrix        g_mWorldView              : packoffset(c8);
};

cbuffer cbData : register(b4)
{
    float4      g_clipPlane;
    float       g_pixelSize;
    //float       g_textureTiling[5];
    float       g_textureTiling0;   // TODO: likely this can become an array against once we pad to float4
    float       g_textureTiling1;
    float       g_textureTiling2;
    float       g_textureTiling3;
    float       g_textureTiling4;
    matrix      g_tangentMatrix;
    matrix      g_binormalMatrix;
};

struct VertexIn
{
    float3      pos     : POSITION;
    float2      uv      : TEXCOORD0;
#ifdef CPU_TERRAIN
    float3      normal  : NORMAL;
    #ifdef CPU_BLEND
    float4      blend   : TEXCOORD1;
    #endif
#endif
};

struct VertexOut
{
    float4      pos     : SV_POSITION;
    float3      normal  : NORMAL;
    float3      binormal: BINORMAL;
    float3      tangent : TANGENT;
    float       height  : TEXCOORD0;
    float3      uv0     : TEXCOORD1;
    float3      uv1     : TEXCOORD2;
    float3      uv2     : TEXCOORD3;
    float3      uv3     : TEXCOORD4;
    float3      uv4     : TEXCOORD5;
    float3      normalWorld : TEXCOORD6;
    float2      uvBase  : TEXCOORD7;
//#ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    float3      posView : TEXCOORD8;
//#endif
#ifdef CPU_BLEND
    float4      blend   : TEXCOORD9;
#endif
#ifdef CLIPPING
    float       clip    : SV_ClipDistance0;
#endif
};

Texture2D    g_heightTexture : register(t0);
SamplerState g_heightSampler : register(s0);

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

VertexOut main( VertexIn Input )
{
    VertexOut Output;

#ifdef CPU_TERRAIN
    float height = Input.pos.y;
#else
    float height = SampleGround(Input.uv);
    Input.pos.y = height;
#endif

    //
    Output.pos = float4(Input.pos, 1);
    Output.pos = mul(Output.pos, g_mWorldViewProjection);

    //
    float maxHeight = (float)146 / (float)255;
    Output.height = height / maxHeight;

#ifdef CPU_TERRAIN
    float3 normal = Input.normal;

    Output.normal = mul(normal, (float3x3)g_mWorldView);
    Output.binormal = mul(Output.normal, g_binormalMatrix);
    Output.tangent = mul(Output.normal, g_tangentMatrix);
#else
    //
    float2 offsets[4] =
    {
        float2(-1, 0),
        float2(1, 0),
        float2(0, 1),
        float2(0,-1)
    };

    float heightT = g_heightTexture.SampleLevel(g_heightSampler, Input.uv + offsets[0] * g_pixelSize, 0).r / maxHeight;
    float heightB = g_heightTexture.SampleLevel(g_heightSampler, Input.uv + offsets[1] * g_pixelSize, 0).r / maxHeight;
    float heightL = g_heightTexture.SampleLevel(g_heightSampler, Input.uv + offsets[2] * g_pixelSize, 0).r / maxHeight;
    float heightR = g_heightTexture.SampleLevel(g_heightSampler, Input.uv + offsets[3] * g_pixelSize, 0).r / maxHeight;

    float3 normal;
    normal.x = (heightR - heightL);
    normal.z = (heightB - heightT);
    normal.y = 1.0f - sqrt((normal.x*normal.x) + (normal.z * normal.z));
    normal = normalize(normal);

    Output.normal = mul(normal, (float3x3)g_mWorldView);
    // weird, but hopefully ok
    Output.binormal = mul(Output.normal, (float3x3)g_binormalMatrix);
    Output.tangent = mul(Output.normal, (float3x3)g_tangentMatrix);
#endif

    //
    float3 pos = mul(Input.pos, (float3x3)g_mWorld);

    Output.uvBase = Input.uv;
    Output.uv0 = float3(pos * g_textureTiling0);
    Output.uv1 = float3(pos * g_textureTiling1);
    Output.uv2 = float3(pos * g_textureTiling2);
    Output.uv3 = float3(pos * g_textureTiling3);
    Output.uv4 = float3(pos * g_textureTiling4);
    Output.normalWorld = mul(normal, (float3x3)g_mWorld);

    float4 pos4 = float4(Input.pos, 1);

//#ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    Output.posView = mul(pos4, g_mWorldView);
//#endif

#ifdef CLIPPING
    Output.clip = dot(mul(pos4, g_mWorld), g_clipPlane);
#endif

#ifdef CPU_BLEND
    Output.blend = Input.blend;
#endif

    //
    return Output;
}
