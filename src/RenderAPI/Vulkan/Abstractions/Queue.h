#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

class Queue
{
public:
    Queue(VkQueue queue)
    {
    }

    void Init(VkQueue queue)
    {
        assert(queue);
        m_vkQueue = queue;
    }

    void Submit(VkCommandBuffer vkCommandBuffer)
    {
        VkSubmitInfo submitInfo = {};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &vkCommandBuffer;

        Submit(submitInfo);
    }

    void Submit(VkSubmitInfo& submitInfo, VkFence vkFence = VK_NULL_HANDLE)
    {
        VK_CHECK(vkQueueSubmit(m_vkQueue, 1, &submitInfo, vkFence));
    }

    void Wait()
    {
        vkQueueWaitIdle(m_vkQueue);
    }

    VkResult Present(VkSemaphore vkWaitSemaphore, VkSwapchainKHR vkSwapChain, uint32_t imageIndex)
    {
        VkPresentInfoKHR presentInfo = {};
        presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;

        presentInfo.waitSemaphoreCount = 1;
        presentInfo.pWaitSemaphores = &vkWaitSemaphore; // semaphore to wait on before presentation can happen

        VkSwapchainKHR swapChains[] = { vkSwapChain };
        presentInfo.swapchainCount = 1;
        presentInfo.pSwapchains = swapChains;		// swap chains to present image to
        presentInfo.pImageIndices = &imageIndex;	// & index of image for swap chain
        presentInfo.pResults = nullptr; // Optional (buffer for return values if we're providing multiple swap chains)
        return vkQueuePresentKHR(m_vkQueue, &presentInfo); // submit request to present image to swap chain
    }

private:
    VkQueue m_vkQueue;
};