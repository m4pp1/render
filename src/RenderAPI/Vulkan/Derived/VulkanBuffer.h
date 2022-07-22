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
    VulkanGenericBuffer(LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const ResourceName& debugName, const void* data, const uint structSize, const uint num, const VkBufferUsageFlagBits usage, const bool isDynamic)
        : m_isDynamic(isDynamic)
    {
        size_t bufferSize = structSize * num;

        if (m_isDynamic)
        {
            m_dynamicBuffer.Init(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, usage, (byte*)data, bufferSize, debugName.NameOrNull());
        }
        else
        {
            m_constBuffer.Init(logicalDevice, tempCommandBuffer, debugName.NameOrNull(), data, bufferSize, usage);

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
    VulkanVertexBuffer(LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const ResourceName& debugName, const void* data, const uint structSize, const uint num, const bool isDynamic)
        : VulkanGenericBuffer(logicalDevice, tempCommandBuffer, debugName, data, structSize, num, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, isDynamic)
    {
    }
};

class VulkanIndexBuffer : public IndexBuffer, public VulkanGenericBuffer
{
public:
    VulkanIndexBuffer(LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const ResourceName& debugName, const void* data, const uint structSize, const uint num, const bool isDynamic)
        : VulkanGenericBuffer(logicalDevice, tempCommandBuffer, debugName, data, structSize, num, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, isDynamic)
    {
    }
};

class VulkanStructuredBuffer : public StructuredBuffer, public VulkanGenericBuffer
{
public:
    VulkanStructuredBuffer(
        LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const ResourceName& debugName, 
        const Vulkan::DescriptorSets set, const uint32_t binding,
        const void* data, const uint structSize, const uint num, const bool isDynamic)
        : VulkanGenericBuffer(logicalDevice, tempCommandBuffer, debugName, data, structSize, num, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, isDynamic)
        , m_descriptorSetID(set)
        , m_bindName(debugName)
    {
        if (m_descriptorSetID != Vulkan::num_DescriptorSet)
        {
            const size_t numSwapIndex = gVulkan.m_swapChain.GetNum();
            VkDevice vkLogicalDevice = logicalDevice->GetDevice();
            const char* debugName = m_bindName.NameOrNull() ? m_bindName.NameOrNull() : "StructuredBuffer";

            #ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER // TODO: add descriptor pool accessors?
            gVulkan.m_descriptorPoolManager.InitDescriptorSetChain(m_descriptorSet, gVulkan.m_descriptorSetLayout[set], gVulkan.m_descriptorPool[set], set, debugName, PoolTracking);
            //m_descriptorSet.Init(logicalDevice, gVulkan.m_descriptorSetLayout[set]->Get(), gVulkan.m_descriptorPool[set]->Get(), set, numSwapIndex, debugName);
            #else
            m_descriptorSet.Init(logicalDevice, gVulkan.m_descriptorSetLayout[set].Get(), gVulkan.m_descriptorPool[set].Get(), set, numSwapIndex, debugName);
            #endif

#ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
            DescriptorSetChain::ChainWrites chainWrites(m_descriptorSet);
            m_dynamicBuffer.ChainWrite<VulkanOptionalUpdatePerFrameBuffer::Write_StorageBuffer>(chainWrites, binding);
            chainWrites.Write(vkLogicalDevice, *gVulkan.m_descriptorSetLayout[set]);
#else
            for (size_t swapIndex = 0; swapIndex < numSwapIndex; ++swapIndex)
            {
                DescriptorSetChain::DescriptorWrites descriptorWrites(m_descriptorSet.Get(swapIndex));
                m_dynamicBuffer.WriteStorageBufferDescriptor(descriptorWrites, binding, swapIndex);
                #ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
                m_descriptorSet.Write(vkLogicalDevice, descriptorWrites, *gVulkan.m_descriptorSetLayout[set]);
                #else
                m_descriptorSet.Write(vkLogicalDevice, descriptorWrites, gVulkan.m_descriptorSetLayout[set]);
                #endif
            }
#endif
        }
    }

    ~VulkanStructuredBuffer()
    {
        #ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
        if (m_descriptorSetID != Vulkan::num_DescriptorSet)
            //m_descriptorSet.Done(&gVulkan.m_logicalDevice, gVulkan.m_descriptorPool[m_descriptorSetID]->Get());
            gVulkan.m_descriptorPoolManager.DoneDesciptorSetChain(m_descriptorSet, gVulkan.m_descriptorPool[m_descriptorSetID], PoolTracking);
        #else
        if (m_descriptorSetID != Vulkan::num_DescriptorSet)
            m_descriptorSet.Done(&gVulkan.m_logicalDevice, gVulkan.m_descriptorPool[m_descriptorSetID].Get());
        #endif
    }

    void Bind(const uint32_t swapIndex)
    {
        Get(swapIndex); // feels wrong, but something has to upload the buffer

        if (m_descriptorSetID != Vulkan::num_DescriptorSet)
        {
            // descriptorSets[]
            const size_t numChains = 1;
            const DescriptorSetChain* chains[1];
            chains[0] = &m_descriptorSet;

            // dynamicOffsets[]
            //std::vector<uint32_t> dynamicOffsets;

            // bind
            gVulkan.CMD_BindDescriptorSetsToCurrentPipeline(m_bindName.NameOrNull(), m_descriptorSetID, chains, numChains, nullptr, 0);
        }
    }

    const bool PoolTracking = false;
    Vulkan::DescriptorSets m_descriptorSetID;
    DescriptorSetChain m_descriptorSet;
    ResourceName m_bindName;
};
