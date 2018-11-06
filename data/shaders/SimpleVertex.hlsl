#include "SimpleShared.hlsl"

//--------------------------------------------------------------------------------------
// Platform variations to fill MatrixData (move into other files?)
//--------------------------------------------------------------------------------------
struct MatrixData
{
    matrix model;
    matrix modelView;
    matrix modelViewProj;
};

#ifdef YAY_VULKAN
    struct PerObjectData
    {
        matrix model;
        matrix modelView;
        matrix modelViewProj;
    };

    // binding,set
    // set 0 is the Global set (ie. GlobalDescriptorSetBinding_ObjectMatrixUniforms, DescriptorSet_Global)
    [[vk::binding(GlobalDescriptorSetBinding_ObjectMatrixUniforms, DescriptorSet_Global)]] cbuffer objectDataUBO
    {
        PerObjectData gObjectData[256];
    };

    [[vk::push_constant]] cbuffer pc
    {
        uint gObjectIndex;
    };

    // binding,set
    // set 0 is the Global set (ie. GlobalDescriptorSetBinding_VertGlobalUniforms, DescriptorSet_Global)
    [[vk::binding(GlobalDescriptorSetBinding_VertGlobalUniforms, DescriptorSet_Global)]] cbuffer ubo
    {
        float4x4 view;
        float4x4 proj;
    };

    void FillMatrixData(inout MatrixData matrixData)
    {
        PerObjectData data = gObjectData[gObjectIndex];

        matrixData.model = data.model;
        matrixData.modelView = data.modelView;
        matrixData.modelViewProj = data.modelViewProj;
    }
#else
    // tbh hoping some of this these structures can become shared
    cbuffer cbPerFrame : register(b0)
    {
        // unused
    };

    cbuffer cbPerObjectGeneric : register(b1)
    {
        matrix        mWorldViewProjection    : packoffset(c0);
        matrix        mWorld                  : packoffset(c4); // previous is matrix, so c offset is 4
        matrix        mWorldView              : packoffset(c8);
    };

    void FillMatrixData(inout MatrixData matrixData)
    {
        matrixData.model = mWorld;
        matrixData.modelView = mWorldView;
        matrixData.modelViewProj = mWorldViewProjection;
    }
#endif

//--------------------------------------------------------------------------------------
// Globals
//--------------------------------------------------------------------------------------

VK_BINDING(MaterialDescriptorSetBinding_VertMaterialUniforms, DescriptorSet_Material) cbuffer cbPerObjectMaterial : register(b2)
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
// Vertex input format
//--------------------------------------------------------------------------------------
struct VS_INPUT
{
    VK_LOCATION(EVulkanLayout_Position)        float4 vPosition    : POSITION;

    #ifdef LIGHTING
    VK_LOCATION(EVulkanLayout_Normal)          float3 vNormal      : NORMAL;
    #ifdef HAS_BINORMALS
    VK_LOCATION(EVulkanLayout_BiNormal)        float3 vBiNormal    : BINORMAL;
    #endif
    #ifdef HAS_TANGENTS
    VK_LOCATION(EVulkanLayout_Tangent)         float3 vTangent     : TANGENT;
    #endif
    #endif

    #ifdef HAS_UV_CHANNEL_0
    VK_LOCATION(EVulkanLayout_TexCoord0)       float2 vTexCoord0   : TEXCOORD0;
    #endif

    #ifdef HAS_UV_CHANNEL_1
    VK_LOCATION(EVulkanLayout_TexCoord1)       float2 vTexCoord1   : TEXCOORD1;
    #endif

    #ifdef HAS_UV_CHANNEL_2
    VK_LOCATION(EVulkanLayout_TexCoord2)       float2 vTexCoord2   : TEXCOORD2;
    #endif

    #ifdef VERTEX_COLOURS
    VK_LOCATION(EVulkanLayout_Colour0)         float4 vColour      : COLOR0;
    #endif

    #ifdef SKINNING
    VK_LOCATION(EVulkanLayout_BlendIndices)    float4 vBlendIndices : BLENDINDICES;
    VK_LOCATION(EVulkanLayout_BlendWeight)     float4 vBlendWeights : BLENDWEIGHT;
    #endif
};

//--------------------------------------------------------------------------------------
// Vertex Shader
//--------------------------------------------------------------------------------------
VS_TO_FS main(VS_INPUT Input)
{
    VS_TO_FS Output;

    Input.vPosition.w = 1.0f; // TODO: fix in ALL source data

    float4 outPosition; // TODO: terrible name

    #ifdef SKINNING
    outPosition  = mul(Input.vPosition, g_boneMatrix[Input.vBlendIndices.x]) * Input.vBlendWeights.x;
    outPosition += mul(Input.vPosition, g_boneMatrix[Input.vBlendIndices.y]) * Input.vBlendWeights.y;
    outPosition += mul(Input.vPosition, g_boneMatrix[Input.vBlendIndices.z]) * Input.vBlendWeights.z;
    outPosition += mul(Input.vPosition, g_boneMatrix[Input.vBlendIndices.w]) * Input.vBlendWeights.w;
    #else
    outPosition = Input.vPosition;
    #endif

    MatrixData matrixData;
    FillMatrixData(matrixData);

    #ifdef NO_WORLD_VIEW_PROJECTION_TRANSFORM
    Output.vPositionClip = outPosition;
    #ifdef YAY_VULKAN
    float4x4 fix =
    {
        float4(1,0,0,0),
        float4(0,-1,0,0),
        float4(0,0,1,0),
        float4(0,0,0,1)
    };
    Output.vPositionClip = fix * outPosition;
    //outPosition.z = (outPosition.z + outPosition.w) / 2.0;
    #endif

    #elif defined(NO_VIEW_PROJECTION_TRANSFORM)
    Output.vPositionClip = mul(outPosition, matrixData.model);
    #else
    Output.vPositionClip = mul(outPosition, matrixData.modelViewProj);
    #endif

    float4x4 xform = matrixData.modelView;

    #if defined(LIGHTING)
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
    float3 vBiNormal = normalize(cross(vNormal, vTangent));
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