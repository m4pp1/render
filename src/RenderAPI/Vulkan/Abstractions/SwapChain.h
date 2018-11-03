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

	void InitDynamicResources();
	void DoneDynamicResources();

	void InitFrameBuffers(VkRenderPass renderPass, VkImageView depthImageView);
	void DoneFrameBuffers();

	void InitCommandBuffers(CommandPool* commandPool);
	void DoneCommandBuffers();

	void Sync();
	VkResult Acquire(uint32_t& imageIndex);
	VkResult Submit(uint32_t imageIndex, VkCommandBuffer vkCommandBuffer);
	void NextFrame();

	size_t GetNum() { return m_vkSwapChainImages.size(); }
	VkExtent2D GetExtent() const { return m_swapChainExtent; }
	VkFormat GetFormat() const { assert(m_swapChainImageFormat != VK_FORMAT_UNDEFINED);  return m_swapChainImageFormat; }
	VkFramebuffer GetFrameBuffer(size_t index) { return m_vkSwapChainFramebuffers[index]; }

	typedef std::vector<CommandBuffer*> TCommandBuffersArray;
	TCommandBuffersArray& GetCommandBuffers() { return m_commandBuffers; }

private:
	void InitSwapChain();
	void DoneSwapChain();

	void InitImageViews();
	void DoneImageViews();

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
	std::vector<ImageView> m_swapChainImageViews;
	std::vector<VkFramebuffer> m_vkSwapChainFramebuffers;
	TCommandBuffersArray m_commandBuffers;
	// one per MaxFramesInFlight
	std::vector<VkSemaphore> m_vkImageAvailableSemaphore;
	std::vector<VkSemaphore> m_vkRenderFinishedSemaphore;
	std::vector<VkFence> m_vkInFlightFences;
	// modulod by MaxFramesInFlight
	size_t m_currentFrame;
};
