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
#include "RenderAPI/Core/Camera/Camera.h"

// if this is disabled, you'll need to specify 'row_major' on the respective shader matrices
#define USE_TRANSPOSED_MATRICES

void Device::SetCamera(Camera* camera, DirectX::XMVECTOR cameraOffset)
{
    // TODO: *some* of this should be in common code
    m_activeCamera = camera;

#if 0
    m_jitterMatrix = DirectX::XMMatrixTranslation(cameraOffset.m128_f32[0], cameraOffset.m128_f32[1], cameraOffset.m128_f32[2]);
#else
    m_jitterMatrix = DirectX::XMMatrixIdentity();
#endif

    for (DeviceInitable* initable : m_initables)
        initable->SetCamera(camera);

    const DirectX::XMMATRIX& viewMatrix = camera->GetViewMatrix();
    DirectX::XMMATRIX projMatrix = camera->GetProjMatrix();
    projMatrix = DirectX::XMMatrixMultiply(projMatrix, m_jitterMatrix);

    // vulkan extras: set view and proj in uniform buffer
    // TODO: the buffer should become device local, it's not much harder to update and avoids sync
    PerViewConstantBuffer ubo = {};
#ifdef USE_TRANSPOSED_MATRICES
    ubo.m_view = XMMatrixTranspose(viewMatrix);
    ubo.m_proj = XMMatrixTranspose(projMatrix);
    ubo.m_invView = XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, viewMatrix));
    ubo.m_invProj = XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, projMatrix));
#else
    memcpy(&ubo.view, &viewMatrix, sizeof(ubo.view));
    memcpy(&ubo.proj, &projMatrix, sizeof(ubo.proj));
    memcpy(&ubo.invView, &DirectX::XMMatrixInverse(NULL, viewMatrix), sizeof(ubo.invView));
    memcpy(&ubo.invProj, &DirectX::XMMatrixInverse(NULL, projMatrix), sizeof(ubo.invProj));
#endif

    //calculate values to restore z buffer depth to scene depth, see "ProjectionA = " in https ://mynameismjp.wordpress.com/2010/09/05/position-from-depth-3/
    float zNear = camera->GetZNear();
    float zFar = camera->GetZFar();

    ubo.m_depthPlanes.x = zFar / (zFar - zNear);
    ubo.m_depthPlanes.y = (-zFar * zNear) / (zFar - zNear);

    ubo.m_specPowerRange.x = s_specPowerRangeMin;
    ubo.m_specPowerRange.y = s_specPowerRangeMax;

    gVulkan.m_vertGlobalUniformChain.Update(&gVulkan.m_logicalDevice, ubo);

    // descriptor write
    std::array<const DescriptorSetChain*, 1> chains;
    std::array<uint32_t, 1> dynamicOffsets;

    chains[0] = &gVulkan.m_viewDescriptorSetChain;
    dynamicOffsets[0] = (uint32_t)gVulkan.m_vertGlobalUniformChain.GetOffset();

    gVulkan.CMD_BindDescriptorSetsToCurrentPipeline("view", Vulkan::DescriptorSet_View, chains.data(), chains.size(), dynamicOffsets.data(), dynamicOffsets.size());
}

// TODO: we could just cache the matrices locally and avoid having to apply cameraOffset each time
void BuildPerObjectData(DirectX::XMMATRIX worldMatrix, Camera* camera, const DirectX::XMMATRIX& jitterMatrix, Vulkan::PerObjectData& data)
{
    DirectX::XMMATRIX view = camera->GetViewMatrix();
    DirectX::XMMATRIX proj = camera->GetProjMatrix();
    proj = DirectX::XMMatrixMultiply(camera->GetProjMatrix(), jitterMatrix);

    DirectX::XMMATRIX modelView = worldMatrix * view;
    DirectX::XMMATRIX modelViewProj = modelView * proj;

    // quite a few assumptions here
    // - model matrix hasn't changed (this is goint to be annoying)
    // - skinning matrices haven't changed (eek!)
    // - proj matrix has't changed
    DirectX::XMMATRIX lastFrameMVP = worldMatrix * camera->GetLastViewMatrix() * proj;

#ifdef USE_TRANSPOSED_MATRICES
    memcpy(&data.model, &XMMatrixTranspose(worldMatrix), sizeof(glm::mat4));
    memcpy(&data.modelView, &XMMatrixTranspose(modelView), sizeof(glm::mat4));
    memcpy(&data.modelViewProj, &XMMatrixTranspose(modelViewProj), sizeof(glm::mat4));
    memcpy(&data.lastModelViewProj, &XMMatrixTranspose(lastFrameMVP), sizeof(glm::mat4));
#else
    memcpy(&data.model, m_worldMatrix, sizeof(glm::mat4));
    memcpy(&data.modelView, modelView, sizeof(glm::mat4));
    memcpy(&data.modelViewProj, modelViewProj, sizeof(glm::mat4));
    memcpy(&data.lastModelViewProj, lastFrameMVP, sizeof(glm::mat4));
#endif
}

void Device::SetObjectRenderData(const ObjectRenderData& renderData)
{
    m_worldMatrix = renderData.m_worldMatrix;

    // write the entry to m_objectMatrixUniformChain
    assert(gVulkan.m_nextObjectIndex < Vulkan::MaxObjectsPerScene);
    unsigned int objectIndex = gVulkan.m_nextObjectIndex++;
    Vulkan::PerObjectData data;
    BuildPerObjectData(m_worldMatrix, m_activeCamera, m_jitterMatrix, data);
    gVulkan.m_objectMatrixUniformChain.Update(&gVulkan.m_logicalDevice, data);

    // descriptor write, reading the offset
    std::array<const DescriptorSetChain*, 1> chains;
    std::array<uint32_t, 1> dynamicOffsets;

    chains[0] = &gVulkan.m_objectDescriptorSetChain;
    dynamicOffsets[0] = (uint32_t)gVulkan.m_objectMatrixUniformChain.GetOffset();

    gVulkan.CMD_BindDescriptorSetsToCurrentPipeline("object", Vulkan::DescriptorSet_Object, chains.data(), chains.size(), dynamicOffsets.data(), dynamicOffsets.size());

    // vulkan extras: set push constants
    Vulkan::PushConstants pushConstants;
    Vulkan::PushConstants::Generic& generic = pushConstants.m_generic;
    generic.objectIndex = objectIndex;
    generic.fade = renderData.m_opacity;
    gVulkan.CMD_SetPushConstants(pushConstants);
}

DirectX::XMMATRIX Device::BuildWorldViewProjectionMatrix(const DirectX::XMMATRIX& worldMatrix, Camera* camera)
{
    Vulkan::PerObjectData data;

    BuildPerObjectData(worldMatrix, camera, m_jitterMatrix, data);

    return *((DirectX::XMMATRIX*)&data.modelViewProj);
}
