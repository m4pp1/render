#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/IndexBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Components/Types/VulkanGenericBuffer.h"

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
	return new VulkanVertexBuffer(
        &gVulkan.m_logicalDevice,
        gVulkan.m_tempCommandBuffer,
		debugName,
		data,
		structSize,
		num,
        isDynamic);
}

IndexBuffer* Device::CreateIndexBuffer(const ResourceName& debugName, const void* data, const UINT num)
{
	return new VulkanIndexBuffer(
        &gVulkan.m_logicalDevice,
        gVulkan.m_tempCommandBuffer,
		debugName,
		data,
		(UINT)sizeof(UINT32),
		num,
        false);
}

void Device::SetVertexBuffer(VertexBuffer* vertexBuffer)
{
	VulkanVertexBuffer* deviceVertexBuffer = (VulkanVertexBuffer*)vertexBuffer;
    gVulkan.m_currCommandBuffer->BindVertexBuffer(gVulkan.m_currPipeline, deviceVertexBuffer->m_buffer.vkBuffer);
}

void Device::SetIndexBuffer(IndexBuffer* indexBuffer)
{
	VulkanIndexBuffer* deviceIndexBuffer = (VulkanIndexBuffer*)indexBuffer;
    gVulkan.m_currCommandBuffer->BindIndexBuffer(deviceIndexBuffer->m_buffer.vkBuffer, VK_INDEX_TYPE_UINT32);
}

// bodged together from bits in Buffer
void* Device::Map(VertexBuffer* vertexBuffer)
{
    VulkanVertexBuffer* deviceVertexBuffer = (VulkanVertexBuffer*)vertexBuffer;

    return deviceVertexBuffer->Map(&gVulkan.m_logicalDevice);
}

void Device::Unmap(VertexBuffer* vertexBuffer)
{
    VulkanVertexBuffer* deviceVertexBuffer = (VulkanVertexBuffer*)vertexBuffer;

    deviceVertexBuffer->Unmap(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer);
}
