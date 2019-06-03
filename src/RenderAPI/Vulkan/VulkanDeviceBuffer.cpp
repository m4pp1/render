#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanBuffer.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipeline.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"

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
    gVulkan.m_currCommandBuffer->BindVertexBuffer(deviceVertexBuffer->Get(gVulkan.m_acquiredImageIndex));
}

void Device::SetIndexBuffer(IndexBuffer* indexBuffer)
{
    VulkanIndexBuffer* deviceIndexBuffer = (VulkanIndexBuffer*)indexBuffer;
    gVulkan.m_currCommandBuffer->BindIndexBuffer(deviceIndexBuffer->Get(gVulkan.m_acquiredImageIndex), VK_INDEX_TYPE_UINT32);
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

    deviceVertexBuffer->Unmap(&gVulkan.m_logicalDevice, gVulkan.m_copyCommandBuffer, false);
}
