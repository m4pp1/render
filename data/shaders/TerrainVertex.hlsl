cbuffer cbPerObjectGeneric : register(b1)
{
    matrix        g_mWorldViewProjection    : packoffset(c0);
    matrix        g_mWorld                  : packoffset(c4); // previous is matrix, so c offset is 4
    matrix        g_mWorldView              : packoffset(c8);
};

cbuffer cbData : register(b4)
{
    float       g_scale;
    float       g_normalScale;
    float       g_pixelSize;
    float       g_padding;
    //float       g_textureTiling[5];
    float       g_textureTiling0;
    float       g_textureTiling1;
    float       g_textureTiling2;
    float       g_textureTiling3;
    float       g_textureTiling4;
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
    float3      normal  : NORMAL;
    float       height  : TEXCOORD0;
    float3      uv0     : TEXCOORD1;
    float3      uv1     : TEXCOORD2;
    float3      uv2     : TEXCOORD3;
    float3      uv3     : TEXCOORD4;
    float3      uv4     : TEXCOORD5;
    float3      normalWorld : TEXCOORD6;
};

VertexOut main( VertexIn Input )
{
    VertexOut Output;

    float height = g_heightTexture.SampleLevel(g_heightSampler, Input.uv, 0).r;
    Input.pos.y = height * g_scale;

    //
    Output.pos = float4(Input.pos, 1);
    Output.pos = mul(Output.pos, g_mWorldViewProjection);

    //
    float maxHeight = (float)146 / (float)255;
    Output.height = height / maxHeight;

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
    normal.x = (heightR - heightL) * g_scale * g_normalScale;
    normal.z = (heightB - heightT) * g_scale * g_normalScale; 
    normal.y = 1.0f - sqrt((normal.x*normal.x) + (normal.z * normal.z));
    normal = normalize(normal);

    Output.normal = mul(normal, (float3x3)g_mWorldView);

    //
    float3 pos = Input.pos / 20.0f; // factor out Terrain::m_scale (which should done in vs anyway)

    Output.uv0 = float3(pos * g_textureTiling0);
    Output.uv1 = float3(pos * g_textureTiling1);
    Output.uv2 = float3(pos * g_textureTiling2);
    Output.uv3 = float3(pos * g_textureTiling3);
    Output.uv4 = float3(pos * g_textureTiling4);
    Output.normalWorld = mul(normal, (float3x3)g_mWorld);

    //
    return Output;
}
