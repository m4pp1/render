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

    void InitSwapChain();
    void DoneSwapChain();

	void InitCommandBuffers(CommandPool* commandPool);
	void DoneCommandBuffers();

	void Sync();
	VkResult Acquire(uint32_t& imageIndex);
	VkResult Submit(uint32_t imageIndex);
	void NextFrame();

    const std::vector<VkImage>& GetSwapChainImages() const { return m_vkSwapChainImages; } // intended for RenderPass

    size_t GetNum() const { return m_vkSwapChainImages.size(); }
    VkExtent2D GetExtent() const { assert(m_swapChainExtent.width); return m_swapChainExtent; }
	VkFormat GetFormat() const { assert(m_swapChainImageFormat != VK_FORMAT_UNDEFINED);  return m_swapChainImageFormat; }

    struct FrameCommandBuffers
    {
        CommandBuffer*      m_copyCommandBuffer;
        CommandBuffer*      m_renderCommandBuffer;
    };

	typedef std::vector<FrameCommandBuffers> TCommandBuffersArray;
	TCommandBuffersArray& GetCommandBuffers() { return m_commandBuffers; }

private:
	void InitSyncObjects();
	void DoneSyncObjects();

private:
	VkPhysicalDevice m_vkPhysicalDevice;
	LogicalDevice* m_logicalDevice;
	WindowSurface* m_windowSurface;

	VkSwapchainKHR m_vkSwapChain;
	VkFormat m_swapChainImageFormat;
	VkExtent2D m_swapChainExtent;

	// one per swap chain image
	std::vector<VkImage> m_vkSwapChainImages;
	TCommandBuffersArray m_commandBuffers;
	// one per MaxFramesInFlight
	std::vector<VkSemaphore> m_vkImageAvailableSemaphore;
    std::vector<VkSemaphore> m_vkCopyCompletedSemaphore;
    std::vector<VkSemaphore> m_vkRenderFinishedSemaphore;
	std::vector<VkFence> m_vkInFlightFences;
	// modulod by MaxFramesInFlight
	size_t m_currentFrame;
};
