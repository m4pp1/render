#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanBuffer.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipelineState.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"

VertexBuffer* Device::CreateVertexBuffer(const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, const VertexLayoutSetup& layoutSetup, const bool isDynamic)
{
    assert(structSize == layoutSetup.GetStructSize());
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

StructuredBuffer* Device::CreateStructuredBuffer(const ResourceName& debugName, const void* data, const GlobalBufferType bufferType, const UINT structSize, const UINT num, const bool isDynamic)
{
    Vulkan::DescriptorSets set = Vulkan::num_DescriptorSet;
    int binding = 0;

#ifdef ENABLE_SKINNING
    if (bufferType == GlobalBufferType_BoneMatrices)
    {
        set = Vulkan::DescriptorSet_Skinning;
        binding = Vulkan::SkinningDescriptorSetBindings_BoneMatrices;
    }
#endif

    return new VulkanStructuredBuffer(
        &gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, debugName,
        set, binding,
        data, structSize, num,
        isDynamic);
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

void* Device::Map(StructuredBuffer* structuredBuffer)
{
    VulkanStructuredBuffer* deviceStructuredBuffer = (VulkanStructuredBuffer*)structuredBuffer;

    return deviceStructuredBuffer->Map(&gVulkan.m_logicalDevice);
}

void Device::Unmap(StructuredBuffer* structuredBuffer)
{
    VulkanStructuredBuffer* deviceStructuredBuffer = (VulkanStructuredBuffer*)structuredBuffer;

    deviceStructuredBuffer->Unmap(&gVulkan.m_logicalDevice, gVulkan.m_copyCommandBuffer, false);
}

void Device::SetGlobalBuffer(const GlobalBufferType bufferType, StructuredBuffer* structuredBuffer)
{
    VulkanStructuredBuffer* deviceStructuredBuffer = (VulkanStructuredBuffer*)structuredBuffer;
    Vulkan::LightingDescriptorSetBindings lightingBinding = Vulkan::num_LightingDescriptorSetBinding;

    switch (bufferType)
    {
    case GlobalBufferType_BoneMatrices:
        deviceStructuredBuffer->Bind(gVulkan.m_acquiredImageIndex);
        return; // abort!
    }
}