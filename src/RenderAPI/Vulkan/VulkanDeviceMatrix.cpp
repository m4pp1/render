/*
 * there are a several options for getting object matrices up
 * 1/ send up model matrix in the per-object push constants.
 *    this is simple and only uses half of our constant buffer limit (guaranteeed 128 bytes)
 *    but means we need to *calculate* MVP and MV in the vertex shader.
 *    - the mvp can be done by transforming model by two matrices in turn (4 instructions each) = 8 instructions
 *    - then we need to transform the normal, binormal and tangent by two matrices
 *      - so either we multiply each by model then view (8 instructions each) = 24
 *      - or we build the 'mv = mul(model, view)' which is 20 instructions (4x MUL+MAD+MAD+MAD+DP3) = 20
 *        and then transform each once = 3x4 = 12
 *        giving a total of 32
 *    - or we can explicitly pass some subset of m,mv,mvp and then we can 
 *      transform pos in 4, same of normal,binormal,tangent = 16 instructions total.
 *      however, we can't fit all 3 matrices into the limited 128 byte push constants
 *      and even if we pick 2, we have no space for anything else
 * 2/ have a UBO per object and select it in each object (not bad, but potentially a lot of objects
 * 3/ use 'dynamic offsets' in the pipeline bind (but this means we have to rebind the pipeline each object
 *    to set the offset)
 * 4/ use the approach here: http://kylehalladay.com/blog/tutorial/vulkan/2018/03/27/SSBO-VS-Uniform-Buffer.html
 *    and allocate a UBO/SSBO (UBO is faster on nvidia) and store all the matrices for the frame in one large buffer
 *    then store an 'index' into that data in the push constant. (also: multi-material objects with the same position can share the same index)
 *    this leaves us tonnes of space in the push constants and we only need to set the UBO at the end of the frame.
 *
 * the last option seemed the best to me, so that's what is used here. 
 * it works with UBO or SSBO, as UBO is faster i'll go with that until i run out of objects, then maybe switch to SSBO if necessary.
 */

#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Core/DebugUtil/Text.h"
#include "RenderAPI/Core/Camera/Camera.h"

// if this is disabled, you'll need to specify 'row_major' on the respective shader matrices
#define USE_TRANSPOSED_MATRICES

void Device::SetCamera(Camera* camera)
{
    // TODO: *some* of this should be in common code
    m_activeCamera = camera;

    Text::SetViewMatrix(camera->GetViewMatrix(), camera->GetProjMatrix());

    // vulkan extras: set view and proj in uniform buffer
    // TODO: the buffer should become device local, it's not much harder to update and avoids sync
    PerViewConstantBuffer ubo = {};
#ifdef USE_TRANSPOSED_MATRICES
    ubo.m_view = XMMatrixTranspose(camera->GetViewMatrix());
    ubo.m_proj = XMMatrixTranspose(camera->GetProjMatrix());
    ubo.m_invView = XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, camera->GetViewMatrix()));
    ubo.m_invProj = XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, camera->GetProjMatrix()));
#else
    memcpy(&ubo.view, &camera->GetViewMatrix(), sizeof(ubo.view));
    memcpy(&ubo.proj, &camera->GetProjMatrix(), sizeof(ubo.proj));
    memcpy(&ubo.invView, &DirectX::XMMatrixInverse(NULL, camera->GetViewMatrix()), sizeof(ubo.invView));
    memcpy(&ubo.invProj, &DirectX::XMMatrixInverse(NULL, camera->GetProjMatrix()), sizeof(ubo.invProj));
#endif

    //calculate values to restore z buffer depth to scene depth, see "ProjectionA = " in https ://mynameismjp.wordpress.com/2010/09/05/position-from-depth-3/
    float zNear = camera->GetZNear();
    float zFar = camera->GetZFar();

    ubo.m_depthPlanes.x = zFar / (zFar - zNear);
    ubo.m_depthPlanes.y = (-zFar * zNear) / (zFar - zNear);

    ubo.m_specPowerRange.x = s_specPowerRangeMin;
    ubo.m_specPowerRange.y = s_specPowerRangeMax;

    gVulkan.m_vertGlobalUniformChain.Update(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, ubo);
}

void BuildPerObjectData(DirectX::XMMATRIX worldMatrix, Camera* camera, Vulkan::PerObjectData& data)
{
    DirectX::XMMATRIX view = camera->GetViewMatrix();
    DirectX::XMMATRIX proj = camera->GetProjMatrix();

    DirectX::XMMATRIX modelView = worldMatrix * view;
    DirectX::XMMATRIX modelViewProj = modelView * proj;

#ifdef USE_TRANSPOSED_MATRICES
    memcpy(&data.model, &XMMatrixTranspose(worldMatrix), sizeof(data.model));
    memcpy(&data.modelView, &XMMatrixTranspose(modelView), sizeof(data.model));
    memcpy(&data.modelViewProj, &XMMatrixTranspose(modelViewProj), sizeof(data.model));
#else
    memcpy(&data.model, m_worldMatrix, sizeof(data.model));
    memcpy(&data.modelView, modelView, sizeof(modelView));
    memcpy(&data.modelViewProj, modelViewProj, sizeof(modelViewProj));
#endif
}

void Device::SetObjectRenderData(const ObjectRenderData& renderData)
{
    m_worldMatrix = renderData.m_worldMatrix;

    /*Camera* camera = GetCamera();

    {
    ConstantBufferMapHelper<PerObjectVertexConstantBuffer> vertex(this, m_perObjectVertexConstantBuffer);
    PerObjectVertexConstantBuffer* cb = vertex.GetData();
    BuildPerObjectVertexConstantBuffer(cb, m_worldMatrix, camera);
    }
    SetVertexConstantBuffer(VertexConstantBufferID_PerObjectGeneric, m_perObjectVertexConstantBuffer);

    {
    ConstantBufferMapHelper<PerObjectPixelConstantBuffer> pixel(this, m_perObjectPixelConstantBuffer);
    PerObjectPixelConstantBuffer* cb = pixel.GetData();
    cb->m_opacity = renderData.m_opacity;
    }
    SetPixelConstantBuffer(PixelConstantBufferID_PerObjectGeneric, m_perObjectPixelConstantBuffer);*/

    assert(gVulkan.m_nextObjectIndex < Vulkan::MaxObjectsPerScene);
    unsigned int objectIndex = gVulkan.m_nextObjectIndex++;
    Vulkan::PerObjectData& data = gVulkan.m_mappedObjectData[objectIndex];
    BuildPerObjectData(m_worldMatrix, m_activeCamera, data);

    // vulkan extras: set push constants
    Vulkan::PushConstants pushConstants;
    Vulkan::PushConstants::Generic& generic = pushConstants.m_generic;
    generic.objectIndex = objectIndex;
    generic.fade = renderData.m_opacity;
    gVulkan.m_currCommandBuffer->PushConstants(gVulkan.m_globalPipelineLayout, Vulkan::PushConstantsStageMask, &pushConstants, sizeof(pushConstants));
}

DirectX::XMMATRIX Device::BuildWorldViewProjectionMatrix(const DirectX::XMMATRIX& worldMatrix, Camera* camera)
{
    Vulkan::PerObjectData data;

    BuildPerObjectData(worldMatrix, camera, data);

    return *((DirectX::XMMATRIX*)&data.modelViewProj);
}

void Device::SetBoneMatrices(const DirectX::XMMATRIX* boneMatrix, const size_t numBoneMatrix)
{
    gVulkan.m_lastSetBoneIndex = gVulkan.m_nextBoneAllocIndex;

    assert(gVulkan.m_nextBoneAllocIndex + numBoneMatrix <= Vulkan::MaxBoneMatrices);
    memcpy(&gVulkan.m_mappedBoneMatrix[gVulkan.m_lastSetBoneIndex], boneMatrix, numBoneMatrix * sizeof(DirectX::XMMATRIX));

    const size_t alignmentBytes = gVulkan.m_logicalDevice.GetUniformBufferAlignment();
    const size_t matrixSize = sizeof(DirectX::XMMATRIX); // 64
    const size_t matrixSlotsAligment = alignmentBytes / matrixSize; // 4
    size_t numAlloc = ((numBoneMatrix + matrixSlotsAligment - 1) / matrixSlotsAligment) * matrixSlotsAligment;

    gVulkan.m_nextBoneAllocIndex += (unsigned int)numAlloc;
}
