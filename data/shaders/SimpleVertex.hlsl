#if defined(HAS_TANGENTS_AND_BINORMALS)
    #define HAS_TANGENTS
    #define HAS_BINORMALS
#endif

//--------------------------------------------------------------------------------------
// Globals
//--------------------------------------------------------------------------------------
cbuffer cbPerFrame : register(b0)
{
    // unused
};

cbuffer cbPerObjectGeneric : register(b1)
{
    matrix        g_mWorldViewProjection    : packoffset(c0);
    matrix        g_mWorld                  : packoffset(c4); // previous is matrix, so c offset is 4
    matrix        g_mWorldView              : packoffset(c8);
};

cbuffer cbPerObjectMaterial : register(b2)
{
    float4        g_mOneOverHeightMapSize   : packoffset(c0); // eg. 256 pixels -> 1/256 (nb. just float4, not matrix. next should be c13)
};

#ifdef SKINNING
cbuffer cbSkinning : register(b3)
{
    matrix      g_boneMatrix[64]; // MaxBoneMatrices
}
#endif

//--------------------------------------------------------------------------------------
// Input / Output structures
//--------------------------------------------------------------------------------------
struct VS_INPUT
{
    float4 vPosition    : POSITION;

    #ifdef LIGHTING
    float3 vNormal      : NORMAL;
    #ifdef HAS_BINORMALS
    float3 vBiNormal    : BINORMAL;
    #endif
    #ifdef HAS_TANGENTS
    float3 vTangent     : TANGENT;
    #endif
    #endif

    #ifdef HAS_UV_CHANNEL_0
    float2 vTexCoord0   : TEXCOORD0;
    #endif

    #ifdef HAS_UV_CHANNEL_1
    float2 vTexCoord1   : TEXCOORD1;
    #endif

    #ifdef HAS_UV_CHANNEL_2
    float2 vTexCoord2   : TEXCOORD2;
    #endif

    #ifdef VERTEX_COLOURS
    float4 vColour      : COLOR0;
    #endif

    #ifdef SKINNING
    float4 vBlendIndices : BLENDINDICES;
    float4 vBlendWeights : BLENDWEIGHT;
    #endif
};

struct VS_OUTPUT
{
    #if defined(LIGHTING) || defined(USE_POSITION_AS_NORMAL)
    float3 vNormal      : NORMAL;
    #ifdef HAS_TANGENTS
    float3 vBiNormal    : BINORMAL;
    float3 vTangent     : TANGENT;
    #endif
    #endif

    #ifdef HAS_UV_CHANNEL_0
    float2 vTexCoord0   : TEXCOORD0;
    #endif

    #ifdef HAS_UV_CHANNEL_1
    float2 vTexCoord1   : TEXCOORD1;
    #endif

    #ifdef HAS_UV_CHANNEL_2
    float2 vTexCoord2   : TEXCOORD2;
    #endif

    #if defined(SPECULAR_LIGHTING) || defined(DEFERRED_LIGHTING)
    float3 vPositionView : TEXCOORD3;
    #endif

    #ifdef HEIGHTMAP_TEXTURE
    float2 vTexCoordT : TEXCOORD4;
    float2 vTexCoordB : TEXCOORD5;
    float2 vTexCoordL : TEXCOORD6;
    float2 vTexCoordR : TEXCOORD7;
    #endif

    #ifdef VERTEX_COLOURS
    float4 vColour      : COLOR0;
    #endif

    float4 vPositionClip    : SV_POSITION;

    //float4 vSize        : PSIZE; // http://answers.unity3d.com/questions/807548/how-do-i-use-psize-in-a-unity-454-shader.html (tbh, didn't help)
};

//--------------------------------------------------------------------------------------
// Vertex Shader
//--------------------------------------------------------------------------------------
VS_OUTPUT main(VS_INPUT Input)
{
    VS_OUTPUT Output;

    Input.vPosition.w = 1.0f; // TODO: fix in ALL source data

    float4 outPosition;

    #ifdef SKINNING
    outPosition  = mul(Input.vPosition, g_boneMatrix[Input.vBlendIndices.x]) * Input.vBlendWeights.x;
    outPosition += mul(Input.vPosition, g_boneMatrix[Input.vBlendIndices.y]) * Input.vBlendWeights.y;
    outPosition += mul(Input.vPosition, g_boneMatrix[Input.vBlendIndices.z]) * Input.vBlendWeights.z;
    outPosition += mul(Input.vPosition, g_boneMatrix[Input.vBlendIndices.w]) * Input.vBlendWeights.w;
    #else
    outPosition = Input.vPosition;
    #endif

    #ifdef NO_WORLD_VIEW_PROJECTION_TRANSFORM
    Output.vPositionClip = outPosition;
    #elif defined(NO_VIEW_PROJECTION_TRANSFORM)
    Output.vPositionClip = mul(outPosition, g_mWorld);
    #else
    Output.vPositionClip = mul(outPosition, g_mWorldViewProjection);
    #endif

    float4x4 xform = g_mWorldView;

    #if defined(SPECULAR_LIGHTING) || defined(DEFERRED_LIGHTING)
    Output.vPositionView = mul(outPosition, xform).xyz;
    #endif

    #ifdef VERTEX_COLOURS
    Output.vColour = Input.vColour;
    #endif

    #ifdef HAS_UV_CHANNEL_0
    Output.vTexCoord0 = Input.vTexCoord0;
    #endif

    #ifdef HAS_UV_CHANNEL_1
    Output.vTexCoord1 = Input.vTexCoord1;
    #endif

    #ifdef HAS_UV_CHANNEL_2
    Output.vTexCoord2 = Input.vTexCoord2;
    #endif

#ifdef LIGHTING
    float3 vNormal = Input.vNormal;
    #ifdef HAS_TANGENTS
    float3 vTangent = Input.vTangent;
    #endif
    #ifdef HAS_BINORMALS
    float3 vBiNormal = Input.vBiNormal;
    #endif

    #ifdef UNSIGNED_NORMAL_ETC
    vNormal   = (vNormal   * 2.0f) - 1.0f;
    #ifdef HAS_TANGENTS
    vTangent  = (vTangent  * 2.0f) - 1.0f;
    #endif
    #ifdef HAS_BINORMALS
    vBiNormal = (vBiNormal * 2.0f) - 1.0f;
    #endif
    #endif

    #if defined(HAS_TANGENTS) && !defined(HAS_BINORMALS)
    // build binormal via Gram-Schmidt orthogonalize
    // (t - n * Dot(n, t)).Normalize()
    float3 vBiNormal;
    vBiNormal = normalize(vTangent - vNormal * dot(vNormal, vTangent));
    #endif

    Output.vNormal   = normalize(mul(vNormal,   xform)); // need normalize() in case of world matrix having scale in (TODO: probably we should move this to PS anyway due to lerping inaccuracies)
    #ifdef HAS_TANGENTS
    Output.vBiNormal = normalize(mul(vBiNormal, xform));
    Output.vTangent  = normalize(mul(vTangent,  xform));
    #endif
#elif defined(USE_POSITION_AS_NORMAL)
    Output.vNormal   = normalize(mul(Input.vPosition, xform));
#endif

    #ifdef HEIGHTMAP_TEXTURE
    Output.vTexCoordT = HEIGHTMAP_TEXTURE_TEXCOORD - float2(0, g_mOneOverHeightMapSize.y);
    Output.vTexCoordB = HEIGHTMAP_TEXTURE_TEXCOORD + float2(0, g_mOneOverHeightMapSize.y);
    Output.vTexCoordL = HEIGHTMAP_TEXTURE_TEXCOORD - float2(g_mOneOverHeightMapSize.x, 0);
    Output.vTexCoordR = HEIGHTMAP_TEXTURE_TEXCOORD + float2(g_mOneOverHeightMapSize.x, 0);
    #endif

    //float size = 1.0f;
    //Output.vSize = float4(size, size, size, size);

    return Output;
}