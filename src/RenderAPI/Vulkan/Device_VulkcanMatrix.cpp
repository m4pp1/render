#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Debug/Text.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"

// if this is disabled, you'll need to specify 'row_major' on the respective shader matrices
#define USE_TRANSPOSED_MATRICES

void Device::SetCamera(Camera* camera)
{
    // TODO: *some* of this should be in common code
	m_activeCamera = camera;

	Text::SetViewMatrix(camera->GetViewMatrix(), camera->GetPerspectiveMatrix());

	// vulkan extras: set view and proj in uniform buffer
	// TODO: the buffer should become device local, it's not much harder to update and avoids sync
	VertGlobalUniforms ubo = {};
#ifdef USE_TRANSPOSED_MATRICES
	memcpy(&ubo.view, &XMMatrixTranspose(camera->GetViewMatrix()), sizeof(ubo.view));
	memcpy(&ubo.proj, &XMMatrixTranspose(camera->GetPerspectiveMatrix()), sizeof(ubo.proj));
#else
    memcpy(&ubo.view, &camera->GetViewMatrix(), sizeof(ubo.view));
    memcpy(&ubo.proj, &camera->GetPerspectiveMatrix(), sizeof(ubo.proj));
#endif
	ubo.proj[1][1] *= -1; // fudge for glm using negated y axis

    m_vertGlobalUniforms.Update(m_logicalDevice, ubo, m_acquiredImageIndex);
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

	// vulkan extras: set push constants
	PushConstants pushConstants;
#ifdef USE_TRANSPOSED_MATRICES
    memcpy(&pushConstants.model, &XMMatrixTranspose(m_worldMatrix), sizeof(pushConstants.model));
#else
    memcpy(&pushConstants.model, &m_worldMatrix, sizeof(pushConstants.model));
#endif
	m_currCommandBuffer->PushConstants(m_globalPipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, &pushConstants, sizeof(pushConstants));
}

DirectX::XMMATRIX Device::BuildWorldViewProjectionMatrix(const DirectX::XMMATRIX& worldMatrix, Camera* camera)
{
	PerObjectVertexConstantBuffer cb;

	BuildPerObjectVertexConstantBuffer(&cb, worldMatrix, camera);

	return cb.m_worldViewProjection;
}

