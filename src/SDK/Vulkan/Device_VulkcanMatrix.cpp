#include "stdafx.h"
#include "Device.h"
#include "DebugUtil/Text.h"
#include "Camera/Camera.h"
#include "SDK/Vulkan/Abstractions/CommandBuffer.h"
#include "SDK/Vulkan/Abstractions/LogicalDevice.h"

void Device::SetCamera(Camera* camera)
{
    // TODO: *some* of this should be in common code
	m_activeCamera = camera;

	Text::SetViewMatrix(camera->GetViewMatrix(), camera->GetPerspectiveMatrix());

	// vulkan extras: set view and proj in uniform buffer
	// TODO: the buffer should become device local, it's not much harder to update and avoids sync
	VertGlobalUniforms ubo = {};
	memcpy(&ubo.view, &camera->GetViewMatrix(), sizeof(ubo.view));
	memcpy(&ubo.proj, &camera->GetPerspectiveMatrix(), sizeof(ubo.proj));
	ubo.proj[1][1] *= -1; // fudge for glm using negated y axis

	VkDevice vkLogicalDevice = m_logicalDevice->GetDevice();
	Buffer& uniformBuffer = m_vertGlobalUniforms[m_acquiredImageIndex];
	void* data = uniformBuffer.Map(vkLogicalDevice, 0, sizeof(ubo));
	memcpy(data, &ubo, sizeof(ubo));
	uniformBuffer.Unmap(vkLogicalDevice);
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
	memcpy(&pushConstants.model, &m_worldMatrix, sizeof(pushConstants.model));
	m_currCommandBuffer->PushConstants(m_pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, &pushConstants, sizeof(pushConstants));
}

DirectX::XMMATRIX Device::BuildWorldViewProjectionMatrix(const DirectX::XMMATRIX& worldMatrix, Camera* camera)
{
	PerObjectVertexConstantBuffer cb;

	BuildPerObjectVertexConstantBuffer(&cb, worldMatrix, camera);

	return cb.m_worldViewProjection;
}

