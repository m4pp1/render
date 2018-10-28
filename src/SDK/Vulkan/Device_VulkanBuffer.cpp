#include "stdafx.h"
#include "Device.h"
#include "Buffer/VertexBuffer.h"
#include "Buffer/IndexBuffer.h"
#include "SDK/Vulkan/Abstractions/LogicalDevice.h"
#include "SDK/Vulkan/Abstractions/CommandBuffer.h"

class VulkanGenericBuffer
{
public:
	VulkanGenericBuffer(LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, const VkBufferUsageFlagBits usage, const bool isDynamic)
        : m_isDynamic(isDynamic)
	{
		size_t bufferSize = structSize * num;

        if (m_isDynamic)
            m_stagingBuffer.InitBase(logicalDevice, bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

		m_buffer.Init(logicalDevice, tempCommandBuffer, data, bufferSize, usage);
	}

	~VulkanGenericBuffer()
	{
		m_buffer.Done(Device::sm_device->m_logicalDevice);

        if (m_isDynamic)
            m_stagingBuffer.Done(Device::sm_device->m_logicalDevice);
    }

    void* Map(LogicalDevice* logicalDevice)
    {
        assert(m_isDynamic);

        return m_stagingBuffer.Map(logicalDevice->GetDevice(), 0, m_stagingBuffer.m_size);
    }

    void Unmap(LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer)
    {
        assert(m_isDynamic);

        m_stagingBuffer.Unmap(logicalDevice->GetDevice());
        m_stagingBuffer.Copy(tempCommandBuffer, logicalDevice, m_stagingBuffer, m_buffer, m_buffer.m_size);
    }

    Buffer m_buffer, m_stagingBuffer;
    bool m_isDynamic;
};

class VulkanVertexBuffer : public VertexBuffer, public VulkanGenericBuffer
{
public:
	VulkanVertexBuffer(LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, const bool isDynamic)
		: VulkanGenericBuffer(logicalDevice, tempCommandBuffer, debugName, data, structSize, num, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, isDynamic)
	{
	}
};

class VulkanIndexBuffer : public IndexBuffer, public VulkanGenericBuffer
{
public:
	VulkanIndexBuffer(LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, const bool isDynamic)
		: VulkanGenericBuffer(logicalDevice, tempCommandBuffer, debugName, data, structSize, num, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, isDynamic)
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
		num,
        isDynamic);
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
		num,
        false);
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

    //assert(m_stagingBuffer.vkBuffer == nullptr); // can only map() a single buffer with this weird approach

    return deviceVertexBuffer->Map(m_logicalDevice);
}

void Device::Unmap(VertexBuffer* vertexBuffer)
{
    VulkanVertexBuffer* deviceVertexBuffer = (VulkanVertexBuffer*)vertexBuffer;

    //assert(m_stagingBuffer.vkBuffer != nullptr);

    deviceVertexBuffer->Unmap(m_logicalDevice, m_tempCommandBuffer);
}
