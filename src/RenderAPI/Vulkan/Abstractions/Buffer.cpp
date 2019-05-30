#include "stdafx.h"
#include "Buffer.h"
#include "LogicalDevice.h"
#include "CommandBuffer.h"
#include "DeferredDestroy.h"

// init supplied data via staging buffer
void Buffer::Init(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, const void* inData, const VkDeviceSize inDataSize, const VkBufferUsageFlagBits bufferFlags)
{
    VkDevice vkLogicalDevice = logicalDevice->GetDevice();

    // create staging buffer and copy in data
    // note: we can avoid VK_MEMORY_PROPERTY_HOST_COHERENT_BIT if we use vkFlushMappedMemoryRanges(), see https://github.com/SaschaWillems/Vulkan/tree/master/examples/dynamicuniformbuffer
    Buffer staging;
    staging.InitCopy(logicalDevice, inData, inDataSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    // create device buffer
    InitBase(logicalDevice, inDataSize, VK_BUFFER_USAGE_TRANSFER_DST_BIT | bufferFlags, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

    // copy staging buffer to the device buffer
    CopyAndWait(commandBuffer, logicalDevice, staging, 0, *this, 0, inDataSize);

    // free the staging buffers
    staging.Done(logicalDevice);
}

// init supplied data and copy
void Buffer::InitCopy(LogicalDevice* logicalDevice, const void* inData, const VkDeviceSize inDataSize, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties)
{
    InitBase(logicalDevice, inDataSize, usage, properties);

    // copy data to staging buffer
    void* mappedData = Map(logicalDevice, 0, inDataSize);
    memcpy(mappedData, inData, (size_t)inDataSize);
    Unmap(logicalDevice);
}

// basic allocation: support funciton
void Buffer::InitBase(LogicalDevice* logicalDevice, VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties)
{
    VkDevice vkLogicalDevice = logicalDevice->GetDevice();

    // create buffer with supplied properties
    VkBufferCreateInfo bufferInfo = {};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = size;
    bufferInfo.usage = usage; // eg. VK_BUFFER_USAGE_VERTEX_BUFFER_BIT
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE; // purely for graphics queue

    VK_CHECK(vkCreateBuffer(vkLogicalDevice, &bufferInfo, nullptr, &m_vkBuffer));

    // request requirements for BUFFER
    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(vkLogicalDevice, m_vkBuffer, &memRequirements);

    // allocate memory
    m_vkMemory = logicalDevice->Alloc(memRequirements, properties);

    // associate memory with buffer
    VK_CHECK(vkBindBufferMemory(vkLogicalDevice, m_vkBuffer, m_vkMemory, 0));

    // TODO: this is a fudge for map() tbh
    m_size = size;
}

void Buffer::Done(LogicalDevice* logicalDevice)
{
    DeferredDestroy::Destroy(m_vkBuffer);
    DeferredDestroy::Destroy(m_vkMemory);
}

void Buffer::CopyNoWait(CommandBuffer* commandBuffer, LogicalDevice* logicalDevice, const Buffer& srcBuffer, const VkDeviceSize srcOffset, Buffer& dstBuffer, const VkDeviceSize dstOffset, VkDeviceSize size)
{
    // issue the copy (TODO: move this to CommandBuffer api?)
    VkBufferCopy copyRegion = {};
    copyRegion.srcOffset = srcOffset;
    copyRegion.dstOffset = dstOffset;
    copyRegion.size = size;
    vkCmdCopyBuffer(commandBuffer->Get(), srcBuffer.m_vkBuffer, dstBuffer.m_vkBuffer, 1, &copyRegion);
}

void Buffer::CopyAndWait(CommandBuffer* commandBuffer, LogicalDevice* logicalDevice, const Buffer& srcBuffer, const VkDeviceSize srcOffset, Buffer& dstBuffer, const VkDeviceSize dst, VkDeviceSize size)
{
    commandBuffer->Begin(true);

    CopyNoWait(commandBuffer, logicalDevice, srcBuffer, 0, dstBuffer, 0, size);

    commandBuffer->End();
    logicalDevice->GetQueue()->Submit(commandBuffer->Get());

    // https://github.com/SaschaWillems/Vulkan/blob/master/examples/triangle/triangle.cpp
    // in flushCommandBuffer() it instead uses a temporary fence, which we then wait on instead of waiting for the whole queue
    logicalDevice->GetQueue()->Wait();
}
