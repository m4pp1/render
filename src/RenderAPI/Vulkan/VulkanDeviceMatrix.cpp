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

void Device::InternalSetCamera(Camera* camera, const PerViewConstantBuffer& cb)
{
    gVulkan.m_vertGlobalUniformChain.Update(&gVulkan.m_logicalDevice, cb);

    // descriptor write
    std::array<const DescriptorSetChain*, 1> chains;
    std::array<uint32_t, 1> dynamicOffsets;

    chains[0] = &gVulkan.m_viewDescriptorSetChain;
    dynamicOffsets[0] = (uint32_t)gVulkan.m_vertGlobalUniformChain.GetOffset();

    gVulkan.CMD_BindDescriptorSetsToCurrentPipeline("view", Vulkan::DescriptorSet_View, chains.data(), chains.size(), dynamicOffsets.data(), dynamicOffsets.size());
}

// TODO: we could just cache the matrices locally and avoid having to apply jitterMatrix each time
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

    memcpy(&data.model, &XMMatrixTranspose(worldMatrix), sizeof(DirectX::XMMATRIX));
    memcpy(&data.modelView, &XMMatrixTranspose(modelView), sizeof(DirectX::XMMATRIX));
    memcpy(&data.modelViewProj, &XMMatrixTranspose(modelViewProj), sizeof(DirectX::XMMATRIX));
    memcpy(&data.lastModelViewProj, &XMMatrixTranspose(lastFrameMVP), sizeof(DirectX::XMMATRIX));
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
