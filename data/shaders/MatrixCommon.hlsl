// common *vertex* shader bits
#include "PushConstants.hlsl"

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

    // binding,set
    // set 0 is the Global set (ie. GlobalDescriptorSetBinding_VertGlobalUniforms, DescriptorSet_Global)
    [[vk::binding(GlobalDescriptorSetBinding_VertGlobalUniforms, DescriptorSet_Global)]] cbuffer ubo
    {
        float4x4 view;
        float4x4 proj;
        float4x4 g_mInvView;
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

