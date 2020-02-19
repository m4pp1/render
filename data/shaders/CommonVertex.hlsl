#include "CommonMatrix.hlsl"
#include "PushConstants.hlsl"

//--------------------------------------------------------------------------------------
// common MatrixData struct
//--------------------------------------------------------------------------------------
struct MatrixData
{
    matrix model;
    matrix modelView;
    matrix modelViewProj;
    #ifdef VELOCITY
    matrix prevModelViewProj;
    #endif
};

//--------------------------------------------------------------------------------------
// Platform variations to fill MatrixData
//--------------------------------------------------------------------------------------
#ifdef YAY_VULKAN
    struct PerObjectData
    {
        matrix model;
        matrix modelView;
        matrix modelViewProj;
        //#ifdef VELOCITY << let's remove the ifdef, as it keeps the size constant
        matrix prevModelViewProj;
        //#endif
    };

    // binding,set
    // set 4 is the Object set (ie. GlobalDescriptorSetBinding_ObjectMatrixUniforms, DescriptorSet_Object)
    [[vk::binding(ObjectDescriptorSetBinding_ObjectMatrixUniforms, DescriptorSet_Object)]] cbuffer objectDataUBO
    {
        PerObjectData gObjectData;
    };

    void FillMatrixData(inout MatrixData matrixData)
    {
        PerObjectData data = gObjectData;

        matrixData.model = data.model;
        matrixData.modelView = data.modelView;
        matrixData.modelViewProj = data.modelViewProj;
        #ifdef VELOCITY
        matrixData.prevModelViewProj = data.prevModelViewProj;
        #endif
    }
#else
    // TODO: can't we reuse struct MatrixData somehow?
    cbuffer cbPerObjectGeneric : register(b1)
    {
        matrix        mWorld                  : packoffset(c0);
        matrix        mWorldView              : packoffset(c4); // previous is matrix, so c offset is 4
        matrix        mWorldViewProjection    : packoffset(c8);
        #ifdef VELOCITY
        matrix        mPrevWorldViewProjection: packoffset(c12);
        #endif
    };

    void FillMatrixData(inout MatrixData matrixData)
    {
        matrixData.model = mWorld;
        matrixData.modelView = mWorldView;
        matrixData.modelViewProj = mWorldViewProjection;
        #ifdef VELOCITY
        matrixData.prevModelViewProj = mPrevWorldViewProjection;
        #endif
    }
#endif

