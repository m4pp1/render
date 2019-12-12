#include "CommonVertex.hlsl"
#include "WaterShared.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer + 4, DescriptorSet_Material) cbuffer cbData : register(b4)
{
    matrix      g_reflectionMatrix;         // moved from cbReflection
    WaterVars   g_waterVars;
    float       g_seaLevel;
    float       g_tiling;
    float2      g_pixelSize;
};

//cbuffer cbReflection : register(b5) // VertexConstantBufferID_Reflection
//{
//}

struct VertexIn
{
    VK_LOCATION(EVulkanLayout_Position)     float3      pos     : POSITION;
    VK_LOCATION(EVulkanLayout_TexCoord0)    float2      uv      : TEXCOORD0;
};

WaterVertexToPixel main( VertexIn input )
{
    WaterVertexToPixel output;

    MatrixData matrixData;
    FillMatrixData(matrixData);

    // position for wave
    float2 uv = input.uv;
    float3 normal = Sample(g_waterVars, uv);

    float4 pos = float4(input.pos, 1);
    pos.y = g_seaLevel;
    pos.y += (1.0f - normal.y) * g_waterVars.g_amplitude;

    output.pos = mul(pos, matrixData.modelViewProj);
    output.posView = mul(pos, matrixData.modelView);

    //
    output.reflPosView = mul(pos, g_reflectionMatrix);

    //
    output.normal = mul(normal, (float3x3)matrixData.modelView);

    // uv
    output.baseUV   = input.uv;
    output.scaledUV = input.uv * g_tiling;

    // inland
    output.inland = 1.0f - g_roughnessTexture.SampleLevel(g_roughnessSampler, input.uv, 0).r;

    //
    return output;
}
