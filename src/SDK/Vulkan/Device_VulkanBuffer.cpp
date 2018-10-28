#include "stdafx.h"
#include "Device.h"
#include "Buffer/VertexBuffer.h"
#include "Buffer/IndexBuffer.h"
#include "SDK/Vulkan/Abstractions/LogicalDevice.h"
#include "SDK/Vulkan/Abstractions/CommandBuffer.h"

class VulkanGenericBuffer
{
public:
	VulkanGenericBuffer(LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, const VkBufferUsageFlagBits usage)
	{
		size_t bufferSize = structSize * num;
		m_buffer.Init(logicalDevice, tempCommandBuffer, data, bufferSize, usage);
	}
	~VulkanGenericBuffer()
	{
		m_buffer.Done(Device::sm_device->m_logicalDevice);
	}

	Buffer m_buffer;
};

class VulkanVertexBuffer : public VertexBuffer, public VulkanGenericBuffer
{
public:
	VulkanVertexBuffer(LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const ResourceName& debugName, const void* data, const UINT structSize, const UINT num)
		: VulkanGenericBuffer(logicalDevice, tempCommandBuffer, debugName, data, structSize, num, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)
	{
	}
};

class VulkanIndexBuffer : public IndexBuffer, public VulkanGenericBuffer
{
public:
	VulkanIndexBuffer(LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const ResourceName& debugName, const void* data, const UINT structSize, const UINT num)
		: VulkanGenericBuffer(logicalDevice, tempCommandBuffer, debugName, data, structSize, num, VK_BUFFER_USAGE_INDEX_BUFFER_BIT)
	{
	}
};

VertexBuffer* Device::CreateVertexBuffer(const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, class VertexLayout* layout, const bool isDynamic)
{
	//return /*DX11VertexBuffer::Create(m_device, debugName, data, num, layout, isDynamic);*/NULL;
	return new VulkanVertexBuffer(
		m_logicalDevice,
		m_tempCommandBuffer,
		debugName,
		data,
		structSize,
		num);
}

IndexBuffer* Device::CreateIndexBuffer(const ResourceName& debugName, const void* data, const UINT num)
{
	//return /*DX11IndexBuffer::Create(m_device, debugName, data, num);*/NULL;
	return new VulkanIndexBuffer(
		m_logicalDevice,
		m_tempCommandBuffer,
		debugName,
		data,
		(UINT)sizeof(UINT32),
		num);
}

void Device::SetVertexBuffer(VertexBuffer* vertexBuffer)
{
	/*DX11VertexBuffer* deviceVertexBuffer = (DX11VertexBuffer*)vertexBuffer;

	// https://msdn.microsoft.com/en-us/library/windows/desktop/bb205117(v=vs.85).aspx#Create_Input_Buffers
	UINT stride = deviceVertexBuffer->m_stride;
	UINT offset = 0;

	ID3D11Buffer* dxBuffer = deviceVertexBuffer->m_d3dBuffer;
	m_immediateContext->IASetVertexBuffers(
	0,              // the first input slot for binding
	1,              // the number of buffers in the array
	&dxBuffer,      // the array of vertex buffers
	&stride,        // array of stride values, one for each buffer
	&offset);       // array of offset values, one for each buffer

	// Set the input layout
	m_immediateContext->IASetInputLayout(deviceVertexBuffer->m_vertexLayout);*/

	VulkanVertexBuffer* deviceVertexBuffer = (VulkanVertexBuffer*)vertexBuffer;
	m_currCommandBuffer->BindVertexBuffer(m_currPipeline, deviceVertexBuffer->m_buffer.vkBuffer);
}

void Device::SetIndexBuffer(IndexBuffer* indexBuffer)
{
	/*DX11IndexBuffer* deviceIndexBuffer = (DX11IndexBuffer*)indexBuffer;

	m_immediateContext->IASetIndexBuffer(deviceIndexBuffer->m_d3dBuffer, DXGI_FORMAT_R32_UINT, 0);*/

	VulkanIndexBuffer* deviceIndexBuffer = (VulkanIndexBuffer*)indexBuffer;
	m_currCommandBuffer->BindIndexBuffer(deviceIndexBuffer->m_buffer.vkBuffer, VK_INDEX_TYPE_UINT32);
}

// bodged together from bits in Buffer
void* Device::Map(VertexBuffer* vertexBuffer)
{
    VulkanVertexBuffer* deviceVertexBuffer = (VulkanVertexBuffer*)vertexBuffer;

    assert(m_stagingBuffer.vkBuffer == nullptr); // can only map() a single buffer with this weird approach

    m_stagingBuffer.InitBase(m_logicalDevice, deviceVertexBuffer->m_buffer.m_size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    return m_stagingBuffer.Map(m_logicalDevice->GetDevice(), 0, deviceVertexBuffer->m_buffer.m_size);
}

void Device::Unmap(VertexBuffer* vertexBuffer)
{
    VulkanVertexBuffer* deviceVertexBuffer = (VulkanVertexBuffer*)vertexBuffer;

    assert(m_stagingBuffer.vkBuffer != nullptr);

    m_stagingBuffer.Unmap(m_logicalDevice->GetDevice());
    m_stagingBuffer.Copy(m_tempCommandBuffer, m_logicalDevice, m_stagingBuffer, deviceVertexBuffer->m_buffer, deviceVertexBuffer->m_buffer.m_size);

    m_stagingBuffer.Done(m_logicalDevice);
    m_stagingBuffer.vkBuffer = nullptr;
}
