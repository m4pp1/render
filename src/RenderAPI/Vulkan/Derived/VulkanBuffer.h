#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/IndexBuffer.h"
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
            m_dynamicBuffer.Init(logicalDevice, bufferSize, usage);

            // initial upload is blocking and done via the tempCommandBuffer
            void* dst = m_dynamicBuffer.Map(logicalDevice, 0, bufferSize);
            memcpy(dst, data, bufferSize);
            m_dynamicBuffer.UnmapAndCopy(logicalDevice, gVulkan.m_tempCommandBuffer, true);

            #ifdef DEBUG_USE_OBJECT_NAMES
            char name[256];
            sprintf_s(name, "%s-staging", debugName.m_text.c_str());
            m_dynamicBuffer.m_stagingBuffer.SetDebugName(logicalDevice, name);

            m_dynamicBuffer.m_deviceBuffer.SetDebugName(logicalDevice, debugName.m_text.c_str());
            #endif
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
        return m_dynamicBuffer.Map(logicalDevice, 0, m_dynamicBuffer.GetSize());
    }

    void Unmap(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, bool blocking)
    {
        assert(m_isDynamic);
        m_dynamicBuffer.UnmapAndCopy(logicalDevice, commandBuffer, blocking);
    }

    VkBuffer Get()
    {
        return m_isDynamic ? m_dynamicBuffer.Get() : m_constBuffer.Get();
    }

    bool                m_isDynamic;
    Buffer              m_constBuffer;
    BufferWithStaging   m_dynamicBuffer;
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
