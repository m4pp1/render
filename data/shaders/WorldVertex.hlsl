#include "CommonVertex.hlsl"
#include "GenericShared.hlsl"

static const float M_PI = 3.14159265f;

//--------------------------------------------------------------------------------------
// Globals
//--------------------------------------------------------------------------------------

VK_BINDING(MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer + MaterialUniformSlot_Default, DescriptorSet_Material) cbuffer cbPerObjectMaterial : register(b2)
{
    float2        g_mOneOverHeightMapSize   : packoffset(c0); // eg. 256 pixels -> 1/256 (nb. just float4, not matrix. next should be c13)
};

//--------------------------------------------------------------------------------------
// Vertex input format
//--------------------------------------------------------------------------------------
struct VS_INPUT
{
    VK_LOCATION(EVulkanLayout_Position)        float4 vPosition    : POSITION;
    VK_LOCATION(EVulkanLayout_TexCoord0)       float2 vTexCoord0   : TEXCOORD0;
};

//--------------------------------------------------------------------------------------
// Vertex Shader
//--------------------------------------------------------------------------------------
VS_TO_FS main(VS_INPUT Input)
{
    VS_TO_FS Output;
    float4 inputPos = float4(Input.vPosition.xyz, 1.0f);

    MatrixData matrixData;
    FillMatrixData(matrixData);

    // since we're a unit sphere, the input position is the normal

    float2 uv = Input.vTexCoord0;
    float scale = 0.5f;
    float elevation = sin(uv.x * M_PI);
    //inputPos *= 1.0f + elevation;
    //inputPos.x += uv.x;

    Output.vPositionClip = mul(inputPos, matrixData.modelViewProj);

    float4x4 xform = matrixData.modelView;
    #if defined(LIGHTING)
    Output.vPositionView = mul(inputPos, xform).xyz;
    #endif

    Output.vTexCoord0 = Input.vTexCoord0;

    // USE_POSITION_AS_NORMAL
    //Output.vNormal   = normalize(mul(inputPos, xform));

    #ifdef HEIGHTMAP_TEXTURE
    Output.vTexCoordT = HEIGHTMAP_TEXTURE_TEXCOORD - float2(0, g_mOneOverHeightMapSize.y);
    Output.vTexCoordB = HEIGHTMAP_TEXTURE_TEXCOORD + float2(0, g_mOneOverHeightMapSize.y);
    Output.vTexCoordL = HEIGHTMAP_TEXTURE_TEXCOORD - float2(g_mOneOverHeightMapSize.x, 0);
    Output.vTexCoordR = HEIGHTMAP_TEXTURE_TEXCOORD + float2(g_mOneOverHeightMapSize.x, 0);
    #endif

#ifdef VELOCITY
    Output.vCurrPos = mul(inputPos, matrixData.modelViewProj);
    Output.vLastPos = mul(inputPos, matrixData.prevModelViewProj);
#endif

    return Output;
}