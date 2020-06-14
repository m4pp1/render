#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#include "ImageView.h"

class LogicalDevice;
class WindowSurface;
class CommandPool;
class CommandBuffer;

class SwapChain
{
public:
    SwapChain();
    void Init(VkPhysicalDevice physicalDevice, LogicalDevice* logicalDevice, WindowSurface* windowSurface);
    void Done();

    void InitSwapChain(LogicalDevice* logicalDevice);
    void DoneSwapChain();

    void InitCommandBuffers(LogicalDevice* logicalDevice, CommandPool* commandPool);
    void DoneCommandBuffers();

    void Sync();
    VkResult Acquire(uint32_t& imageIndex);
    VkResult Submit(uint32_t imageIndex);
    void NextFrame();

    size_t GetNum() const { return m_swapIndexData.size(); }
    VkExtent2D GetExtent() const { assert(m_swapChainExtent.width); return m_swapChainExtent; }
    VkFormat GetFormat() const { assert(m_swapChainImageFormat != VK_FORMAT_UNDEFINED);  return m_swapChainImageFormat; }
    VkSurfaceTransformFlagBitsKHR GetTransform() const { return m_swapChainTransform; }

    struct SwapIndexData
    {
        CommandBuffer*      m_copyCommandBuffer;
        CommandBuffer*      m_renderCommandBuffer;
        VkImage             m_vkSwapChainImage;
    };

    const std::vector<SwapIndexData>& GetSwapIndexData() const { return m_swapIndexData; }

private:
    void InitSyncObjects(LogicalDevice* logicalDevice);
    void DoneSyncObjects();

private:
    VkPhysicalDevice m_vkPhysicalDevice;
    LogicalDevice* m_logicalDevice;
    WindowSurface* m_windowSurface;

    VkSwapchainKHR m_vkSwapChain;
    VkFormat m_swapChainImageFormat;
    VkExtent2D m_swapChainExtent;
    VkSurfaceTransformFlagBitsKHR m_swapChainTransform;

    // one per swap chain image
    std::vector<SwapIndexData> m_swapIndexData;

    // one per MaxFramesInFlight
    struct InFlightData
    {
        VkSemaphore m_vkImageAvailableSemaphore;
        VkSemaphore m_vkCopyCompletedSemaphore;
        VkSemaphore m_vkRenderFinishedSemaphore;
        VkFence     m_vkFence;
    };
    std::vector<InFlightData> m_inFlightData;

    // modulod by MaxFramesInFlight
    size_t m_inFlightFrame;
};
