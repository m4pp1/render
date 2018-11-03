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
#include "RenderAPI/Vulkan/Device_Vulkan.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Core/Debug/Text.h"
#include "RenderAPI/Core/Camera/Camera.h"

// if this is disabled, you'll need to specify 'row_major' on the respective shader matrices
#define USE_TRANSPOSED_MATRICES

void Vulkan::VulkanMatrix_BeginFrame()
{
    m_nextObjectIndex = 0;

    // we have a separate uniform buffer per swap image, so we can safely modify it
    Buffer& perFrameObjectsBuffer = m_objectMatrixUniforms.m_buffer[m_acquiredImageIndex];
    m_mappedObjectData = (PerObjectData*)perFrameObjectsBuffer.Map(GetVkDevice(), 0, TotalPerObjectDataSize);
}

void Vulkan::VulkanMatrix_EndFrame()
{
    // since all Buffers are currently host visible & coherent, we don't need to manually upload
    Buffer& perFrameObjectsBuffer = m_objectMatrixUniforms.m_buffer[m_acquiredImageIndex];
    perFrameObjectsBuffer.Unmap(GetVkDevice());

    m_mappedObjectData = nullptr;
}

void Device::SetCamera(Camera* camera)
{
    // TODO: *some* of this should be in common code
	m_activeCamera = camera;

	Text::SetViewMatrix(camera->GetViewMatrix(), camera->GetProjMatrix());

	// vulkan extras: set view and proj in uniform buffer
	// TODO: the buffer should become device local, it's not much harder to update and avoids sync
	Vulkan::VertGlobalUniforms ubo = {};
#ifdef USE_TRANSPOSED_MATRICES
	memcpy(&ubo.view, &XMMatrixTranspose(camera->GetViewMatrix()), sizeof(ubo.view));
	memcpy(&ubo.proj, &XMMatrixTranspose(camera->GetProjMatrix()), sizeof(ubo.proj));
#else
    memcpy(&ubo.view, &camera->GetViewMatrix(), sizeof(ubo.view));
    memcpy(&ubo.proj, &camera->GetProjMatrix(), sizeof(ubo.proj));
#endif
	ubo.proj[1][1] *= -1; // fudge for glm using negated y axis

    gVulkan.m_vertGlobalUniformChain.Update(&gVulkan.m_logicalDevice, ubo, gVulkan.m_acquiredImageIndex);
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

    DirectX::XMMATRIX view = m_activeCamera->GetViewMatrix();
    DirectX::XMMATRIX proj = m_activeCamera->GetProjMatrix();
    proj.r[1].m128_f32[1] *= -1; // fudge for glm using negated y axis

    DirectX::XMMATRIX modelView = m_worldMatrix * view;
    DirectX::XMMATRIX modelViewProj = modelView * proj;
        
#ifdef USE_TRANSPOSED_MATRICES
    memcpy(&data.model, &XMMatrixTranspose(m_worldMatrix), sizeof(data.model));
    memcpy(&data.modelView, &XMMatrixTranspose(modelView), sizeof(data.model));
    memcpy(&data.modelViewProj, &XMMatrixTranspose(modelViewProj), sizeof(data.model));
#else
    memcpy(&data.model, m_worldMatrix, sizeof(data.model));
    memcpy(&data.modelView, modelView, sizeof(modelView));
    memcpy(&data.modelViewProj, modelViewProj, sizeof(modelViewProj));
#endif

	// vulkan extras: set push constants
	Vulkan::PushConstants pushConstants;
    pushConstants.objectIndex = objectIndex;
    gVulkan.m_currCommandBuffer->PushConstants(gVulkan.m_globalPipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, &pushConstants, sizeof(pushConstants));
}

DirectX::XMMATRIX Device::BuildWorldViewProjectionMatrix(const DirectX::XMMATRIX& worldMatrix, Camera* camera)
{
	PerObjectVertexConstantBuffer cb;

	BuildPerObjectVertexConstantBuffer(&cb, worldMatrix, camera);

	return cb.m_worldViewProjection;
}
