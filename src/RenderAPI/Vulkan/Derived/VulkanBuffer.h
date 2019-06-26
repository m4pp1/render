#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Util/VulkanOptionalUpdatePerFrameBuffer.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/IndexBuffer.h"
#include "RenderAPI/Base/Buffer/StructuredBuffer.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"

class VulkanGenericBuffer
{
public:
    VulkanGenericBuffer(LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, const VkBufferUsageFlagBits usage, const bool isDynamic)
        : m_isDynamic(isDynamic)
    {
        size_t bufferSize = structSize * num;

        if (m_isDynamic)
        {
            m_dynamicBuffer.Init(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, usage, (BYTE*)data, bufferSize, debugName.m_text.c_str());
        }
        else
        {
            m_constBuffer.Init(logicalDevice, tempCommandBuffer, data, bufferSize, usage);

            #ifdef DEBUG_USE_OBJECT_NAMES
            m_constBuffer.SetDebugName(logicalDevice, debugName.m_text.c_str());
            #endif
        }
    }

    ~VulkanGenericBuffer()
    {
        if (m_isDynamic)
            m_dynamicBuffer.Done(&gVulkan.m_logicalDevice);
        else
            m_constBuffer.Done(&gVulkan.m_logicalDevice);
    }

    void* Map(LogicalDevice* logicalDevice)
    {
        assert(m_isDynamic);
        return m_dynamicBuffer.Map();
    }

    void Unmap(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, bool blocking)
    {
        assert(m_isDynamic);
        assert(!blocking); // currently don't support this

        m_dynamicBuffer.Unmap();
    }

    VkBuffer Get(const uint32_t swapIndex)
    {
        if (m_isDynamic)
        {
            if (m_dynamicBuffer.IsDirty(swapIndex))
                m_dynamicBuffer.Upload(gVulkan.m_perFrameBuffer, swapIndex);

            return m_dynamicBuffer.Get(swapIndex);
        }

        return m_constBuffer.Get();
    }

    bool                m_isDynamic;
    Buffer              m_constBuffer;
    VulkanOptionalUpdatePerFrameBuffer  m_dynamicBuffer;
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

class VulkanStructuredBuffer : public StructuredBuffer, public VulkanGenericBuffer
{
public:
    VulkanStructuredBuffer(LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, const bool isDynamic)
        : VulkanGenericBuffer(logicalDevice, tempCommandBuffer, debugName, data, structSize, num, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, isDynamic)
    {
    }
};
