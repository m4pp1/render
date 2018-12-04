#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/IndexBuffer.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"

// TODO: this is effectively now the same as BufferWithStaging
class VulkanGenericBuffer
{
public:
    VulkanGenericBuffer(LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, const VkBufferUsageFlagBits usage, const bool isDynamic)
        : m_isDynamic(isDynamic)
    {
        size_t bufferSize = structSize * num;

        if (m_isDynamic)
        {
            m_stagingBuffer.InitBase(logicalDevice, bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

            #ifdef DEBUG_USE_OBJECT_NAMES
            std::string stagingName = debugName.m_text;
            stagingName.append("-staging");
            gVulkan.SetObjectName(VK_DEBUG_REPORT_OBJECT_TYPE_BUFFER_EXT, (uint64_t)m_stagingBuffer.m_vkBuffer, stagingName.c_str());
            #endif
        }

        m_buffer.Init(logicalDevice, tempCommandBuffer, data, bufferSize, usage);

        #ifdef DEBUG_USE_OBJECT_NAMES
        gVulkan.SetObjectName(VK_DEBUG_REPORT_OBJECT_TYPE_BUFFER_EXT, (uint64_t)m_buffer.m_vkBuffer, debugName.m_text.c_str());
        #endif
    }

    ~VulkanGenericBuffer()
    {
        m_buffer.Done(&gVulkan.m_logicalDevice);

        if (m_isDynamic)
            m_stagingBuffer.Done(&gVulkan.m_logicalDevice);
    }

    void* Map(LogicalDevice* logicalDevice)
    {
        assert(m_isDynamic);

        return m_stagingBuffer.Map(logicalDevice, 0, m_stagingBuffer.m_size);
    }

    void Unmap(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, bool blocking)
    {
        assert(m_isDynamic);

        m_stagingBuffer.Unmap(logicalDevice);
        if (blocking)
            m_stagingBuffer.CopyAndWait(commandBuffer, logicalDevice, m_stagingBuffer, m_buffer, m_buffer.m_size);
        else
            m_stagingBuffer.CopyNoWait(commandBuffer, logicalDevice, m_stagingBuffer, m_buffer, m_buffer.m_size);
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
