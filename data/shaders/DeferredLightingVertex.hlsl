#include "VulkanBindings.hlsl"
#include "VulkanSemantics.hlsl"
#include "MatrixCommon.hlsl"

//#ifdef WORLD_SPACE
//#else
// USE_LIGHT_UBO
VK_BINDING(MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
{
    float4x4    g_matInvProjection      : packoffset(c0);
    float4x4    g_projection            : packoffset(c4);
};
//#endif

struct VSInput
{
    VK_LOCATION(EVulkanLayout_Position)         float3 vPosition    : POSITION;
};

struct VSOutput
{
    /*location not needed*/                     float4 vPosition    : SV_POSITION;

    VK_LOCATION(EVulkanLayout_TexCoord0)        float2 vUV          : TEXCOORD0;
    VK_LOCATION(EVulkanLayout_TexCoord1)        float3 vViewRay     : TEXCOORD1;
};

void main( VSInput Input, out VSOutput Output)
{
    MatrixData matrixData;
    FillMatrixData(matrixData);

#ifdef WORLD_SPACE
    // position is in local space, transform to view space
    Output.vPosition = mul( float4(Input.vPosition, 1), /*g_matWorldView*/matrixData.modelView);
    float3 positionVS = Output.vPosition.xyz;
#else
    // position is already in clip space (-1 .. 1)
    Output.vPosition = float4(Input.vPosition, 1);
    // build a view space position
    float3 positionVS = mul(Output.vPosition, g_matInvProjection).xyz;
#endif

#ifdef WORLD_SPACE_INTER_IN_PS // doesn't seem to be necessary
    Output.vViewRay = positionVS; // write the position, NOT the view ray
#else
    Output.vViewRay = float3(positionVS.xy / positionVS.z, 1.0f); // it worked without /z, but iirc we /should/ have a normalise in ps without this
#endif

#ifdef WORLD_SPACE
    // finally transform the position to clip space
    Output.vPosition = mul(Output.vPosition, g_projection); // on vulkan, we can use proj

    // we can use this for the UV too (once we flip Y)
    Output.vUV = Output.vPosition.xy;
    Output.vUV /= Output.vPosition.w;
    Output.vUV = (Output.vUV + 1.0f) / 2.0f;
#else
    Output.vUV = (Output.vPosition.xy + 1.0f) / 2.0f;
#endif

    Output.vUV.y = 1.0f - Output.vUV.y;
}
