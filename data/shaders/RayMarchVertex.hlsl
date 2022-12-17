#include "CommonVertex.hlsl"
#include "RayMarchShared.hlsl"

struct VS_INPUT
{
    VK_LOCATION(EVulkanLayout_Position)        float4 vPosition    : POSITION;
};

VS_TO_FS main(VS_INPUT Input)
{
    float4 inputPos = float4(Input.vPosition.xyz, 1.0f);

    MatrixData matrixData;
    FillMatrixData(matrixData);

    VS_TO_FS Output;
    Output.vPositionWorld = mul(inputPos, matrixData.model).xyz;
    Output.vPositionView  = mul(inputPos, matrixData.modelView).xyz;
    Output.vPositionClip = mul(inputPos, matrixData.modelViewProj);

    return Output;
}
