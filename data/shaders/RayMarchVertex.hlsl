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
    Output.vPositionClip = mul(inputPos, matrixData.modelViewProj);

    float4x4 xform = matrixData.modelView;
    Output.vPositionView = mul(inputPos, xform).xyz;

    return Output;
}
