// a command buffer is filled, then submitted to a queue
// note: ideally all calls starting "vkCmd" should be done in here

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

class CommandBuffer
{
public:
    CommandBuffer(VkDevice vkLogicalDevice, VkCommandPool vkCommandPool)
    {
        VkCommandBufferAllocateInfo allocInfo = {};
        allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocInfo.commandPool = vkCommandPool;
        allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocInfo.commandBufferCount = 1;

        VK_CHECK(vkAllocateCommandBuffers(vkLogicalDevice, &allocInfo, &m_vkCommandBuffer));
    }

    ~CommandBuffer()
    {
        // command buffers are freed when their command pool is freed
        // though we *can* explicitly free them with vkFreeCommandBuffers()
    }

    // oneShot: false for temporary buffers, true for swap chain buffers
    void Begin(bool oneShot)
    {
        VkCommandBufferBeginInfo beginInfo = {};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        beginInfo.flags = oneShot ? VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT : VK_COMMAND_BUFFER_USAGE_SIMULTANEOUS_USE_BIT;
        beginInfo.pInheritanceInfo = nullptr; // Optional (secondary command buffers, which to inherit from)

        VK_CHECK(vkBeginCommandBuffer(m_vkCommandBuffer, &beginInfo));
    }

    void End()
    {
        VK_CHECK(vkEndCommandBuffer(m_vkCommandBuffer));
    }

    void BeginPass(const VkRenderPassBeginInfo& beginPassInfo)
    {
        // all commands start vkCmd and take a command buffer as first param
        // final param here is how commands will be provided: inline, or from secondary buffers (sounds more flexible)
        vkCmdBeginRenderPass(m_vkCommandBuffer, &beginPassInfo, VK_SUBPASS_CONTENTS_INLINE);
    }

    void EndPass()
    {
        vkCmdEndRenderPass(m_vkCommandBuffer);
    }

    void SetViewport(const int offsetX, const int offsetY, const int extentX, const int extentY)
    {
        VkViewport viewport;
        viewport = {};

        // -ve height & y fix to avoid vulkan flips elsewhere: VK_KHR_MAINTENANCE1_EXTENSION_NAME
        viewport.x = (float)offsetX;
        viewport.y = (float)offsetY+extentY;
        viewport.width = (float)extentX;
        viewport.height = (float)-extentY;

        viewport.minDepth = 0.0f;
        viewport.maxDepth = 1.0f;
        vkCmdSetViewport(m_vkCommandBuffer, 0, 1, &viewport);
    }

    void SetScissor(const int offsetX, const int offsetY, const int extentX, const int extentY)
    {
        VkRect2D scissor;
        scissor = {}; // nb. we can override scissor (for deferred lighting), and some other pipeline properties
        scissor.offset = { offsetX, offsetY };
        scissor.extent.width = extentX;
        scissor.extent.height = extentY;
        vkCmdSetScissor(m_vkCommandBuffer, 0, 1, &scissor);
    }

    void BindPipeline(VkPipeline vkGraphicsPipeline)
    {
        // bind a pipeline (second param could be _COMPUTE)
        vkCmdBindPipeline(m_vkCommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vkGraphicsPipeline);
    }

    void BindVertexBuffer(VkBuffer vkVertexBuffer)
    {
        VkBuffer vertexBuffers[] = { vkVertexBuffer };
        VkDeviceSize offsets[] = { 0 };
        vkCmdBindVertexBuffers(m_vkCommandBuffer, 0, 1, vertexBuffers, offsets);
    }

    void BindIndexBuffer(VkBuffer vkIndexBuffer, VkIndexType indexType)
    {
        vkCmdBindIndexBuffer(m_vkCommandBuffer, vkIndexBuffer, 0, indexType);
    }

    void BindDescriptorSets(VkPipelineLayout vkPipelineLayout, size_t firstDescriptorSet, size_t numDescriptorSets, const VkDescriptorSet* descriptorSets, const std::vector<uint32_t>& dynamicOffsets)
    {
        vkCmdBindDescriptorSets(
            m_vkCommandBuffer,
            VK_PIPELINE_BIND_POINT_GRAPHICS,
            vkPipelineLayout, // descriptor sets can be used with any pipeline
            (uint32_t)firstDescriptorSet, // first set index
            (uint32_t)numDescriptorSets, // number of sets
            descriptorSets,
            (uint32_t)dynamicOffsets.size(), dynamicOffsets.data());
    }

    // eg. VK_SHADER_STAGE_VERTEX_BIT
    void PushConstants(VkPipelineLayout vkPipelineLayout, VkShaderStageFlagBits stage, void* pData, uint32_t size, uint32_t offset = 0)
    {
        vkCmdPushConstants(
            m_vkCommandBuffer,
            vkPipelineLayout,
            stage,
            offset,
            size,
            pData);
    }

    void Draw(const size_t numVertices)
    {
        vkCmdDraw(
            m_vkCommandBuffer,
            (uint32_t)numVertices,
            1,	// instanceCount
            0,	// firstVertex
            0);	// firstInstance
    }

    void DrawIndexed(const size_t numIndices)
    {
        vkCmdDrawIndexed(
            m_vkCommandBuffer,
            (uint32_t)numIndices, // indexCount
            1,  // instanceCount
            0,  // firstIndex
            0,  // vertexOffset
            0);	// firstInstance
    }

    VkCommandBuffer Get() const { return m_vkCommandBuffer; }

private:
    VkCommandBuffer m_vkCommandBuffer;
};

class CommandBufferBlock
{
public:
    CommandBufferBlock(CommandBuffer* commandBuffer, Queue* queue)
        : m_commandBuffer(commandBuffer)
        , m_queue(queue)
    {
        commandBuffer->Begin(true);

    }
    ~CommandBufferBlock()
    {
        m_commandBuffer->End();

        m_queue->Submit(m_commandBuffer->Get());
        m_queue->Wait();
    }

    CommandBuffer* GetBuffer() { return m_commandBuffer; }
    VkCommandBuffer Get() { return m_commandBuffer->Get(); }

private:
    CommandBuffer* m_commandBuffer;
    Queue* m_queue;
};