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

StructuredBuffer* Device::CreateStructuredBuffer(const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, const bool isDynamic)
{
    return new VulkanStructuredBuffer(
        &gVulkan.m_logicalDevice,
        gVulkan.m_tempCommandBuffer,
        debugName,
        data,
        structSize,
        num,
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

void Device::SetGlobalStructuredBuffer(const UINT slot, StructuredBuffer* structuredBuffer)
{
    VulkanStructuredBuffer* deviceStructuredBuffer = (VulkanStructuredBuffer*)structuredBuffer;

    // desciptor write
    size_t swapIndex = gVulkan.m_acquiredImageIndex;
    DescriptorSetChain::DescriptorWrites descriptorWrites(gVulkan.m_miscDescriptorSetChain.Get(swapIndex));
    descriptorWrites.SetStorageBuffer((int)slot, deviceStructuredBuffer->Get((uint32_t)swapIndex), 0, VK_WHOLE_SIZE, false);
    gVulkan.m_miscDescriptorSetChain.Write(gVulkan.GetVkDevice(), descriptorWrites, gVulkan.m_descriptorSetLayout[Vulkan::DescriptorSet_Misc]);

    // descriptorSets[]
    const size_t numChains = 1;
    const DescriptorSetChain* chains[1];
    chains[0] = &gVulkan.m_miscDescriptorSetChain;

    // dynamicOffsets[]
    std::vector<uint32_t> dynamicOffsets;

    // bind
    gVulkan.CMD_BindDescriptorSetsToCurrentPipeline("misc", Vulkan::DescriptorSet_Misc, chains, numChains, dynamicOffsets);
}