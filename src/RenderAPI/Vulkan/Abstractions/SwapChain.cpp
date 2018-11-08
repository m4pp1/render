#include "stdafx.h"
#include "SwapChain.h"
#include "PhysicalDevice.h"
#include "LogicalDevice.h" // only needed for handle
#include "WindowSurface.h" // only needed for handle
#include "CommandPool.h" // only needed for handle
#include "CommandBuffer.h"

static const int MaxFramesInFlight = 2;

SwapChain::SwapChain()
	: m_vkPhysicalDevice(nullptr)
	, m_logicalDevice(nullptr)
	, m_windowSurface(nullptr)
	, m_currentFrame(0)
{
}

void SwapChain::Init(VkPhysicalDevice physicalDevice, LogicalDevice* logicalDevice, WindowSurface* windowSurface)
{
    m_vkPhysicalDevice = physicalDevice;
    m_logicalDevice = logicalDevice;
    m_windowSurface = windowSurface;
    m_currentFrame = 0;

    InitSyncObjects();
}

void SwapChain::Done()
{
	//Cleanup(); << cleanup should have already been called externally
	DoneSyncObjects();
}

void SwapChain::Sync()
{
	vkWaitForFences(m_logicalDevice->GetDevice(), 1, &m_vkInFlightFences[m_currentFrame], VK_TRUE, std::numeric_limits<uint64_t>::max());
}

VkResult SwapChain::Acquire(uint32_t& imageIndex)
{
	return vkAcquireNextImageKHR(
		m_logicalDevice->GetDevice(),
		m_vkSwapChain,
		std::numeric_limits<uint64_t>::max(), // timeout (none)
		m_vkImageAvailableSemaphore[m_currentFrame], VK_NULL_HANDLE, // signalled when presentation has finished using image
		&imageIndex);
}

VkResult SwapChain::Submit(uint32_t imageIndex, VkCommandBuffer vkCommandBuffer)
{
	// semaphores
	VkSemaphore imageAvailableSemaphore = m_vkImageAvailableSemaphore[m_currentFrame];
	VkSemaphore renderFinishedSemaphore = m_vkRenderFinishedSemaphore[m_currentFrame];
	VkFence renderFinishedFence = m_vkInFlightFences[m_currentFrame];

	// queue the submit the command buffer
	// - pre:  wait for imageAvailableSemaphore
	// - post: signal renderFinishedSemaphore & renderFinishedFence (once command buffer execution completed)
	VkSubmitInfo submitInfo = {};
	submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

	VkSemaphore waitSemaphores[] = { imageAvailableSemaphore };
	VkPipelineStageFlags waitStages[] = { VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };
	submitInfo.waitSemaphoreCount = 1;
	submitInfo.pWaitSemaphores = waitSemaphores; // semaphore to wait on before executaion
	submitInfo.pWaitDstStageMask = waitStages;   // what specifically to wait for for this semaphore

	submitInfo.commandBufferCount = 1;
	submitInfo.pCommandBuffers = &vkCommandBuffer;

	submitInfo.pSignalSemaphores = &renderFinishedSemaphore;
	submitInfo.signalSemaphoreCount = 1;

	vkResetFences(m_logicalDevice->GetDevice(), 1, &renderFinishedFence);

	m_logicalDevice->GetQueue()->Submit(
		submitInfo,
		renderFinishedFence);

	// queue the present
	// - pre: wait for renderFinishedSemaphore
	return m_logicalDevice->GetQueue()->Present(
		renderFinishedSemaphore,
		m_vkSwapChain,
		imageIndex);
}

void SwapChain::NextFrame()
{
	m_currentFrame = (m_currentFrame + 1) % MaxFramesInFlight;
}

void SwapChain::InitDynamicResources()
{
	InitSwapChain();
	InitImageViews();
}

void SwapChain::DoneDynamicResources()
{
	DoneImageViews();
	DoneSwapChain();
}

void SwapChain::InitSwapChain()
{
	PhysicalDevice::SwapChainSupport swapChainSupport(m_vkPhysicalDevice, m_windowSurface->Get());

	VkSurfaceFormatKHR surfaceFormat = swapChainSupport.FindBestFormat(); // could likely hardcode
	VkPresentModeKHR presentMode = swapChainSupport.FindBestPresentMode(); // could likely hardcode
	VkExtent2D extent = swapChainSupport.ChooseSwapExtent(m_windowSurface->GetHWND());

	uint32_t imageCount = swapChainSupport.capabilities.minImageCount + 1;
	if (swapChainSupport.capabilities.maxImageCount > 0 && imageCount > swapChainSupport.capabilities.maxImageCount)
	{
		imageCount = swapChainSupport.capabilities.maxImageCount;
	}

	VkSwapchainCreateInfoKHR createInfo = {};
	createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
	createInfo.surface = m_windowSurface->Get();

	createInfo.minImageCount = imageCount;
	createInfo.imageFormat = surfaceFormat.format;
	createInfo.imageColorSpace = surfaceFormat.colorSpace;
	createInfo.imageExtent = extent;
	createInfo.imageArrayLayers = 1; // 2 for stereo
	createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT; // VK_IMAGE_USAGE_TRANSFER_DST_BIT for post-processing

    // we only support a single queue (m_graphicsAndPresentQueue), so don't bother with VK_SHARING_MODE_CONCURRENT fallback
	createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
	createInfo.queueFamilyIndexCount = 0; // Optional
	createInfo.pQueueFamilyIndices = nullptr; // Optional

	createInfo.preTransform = swapChainSupport.capabilities.currentTransform;
	createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;

	createInfo.presentMode = presentMode;
	createInfo.clipped = VK_TRUE;

	createInfo.oldSwapchain = VK_NULL_HANDLE; // used when recreating swap chain, eg. from resize

	VK_CHECK(vkCreateSwapchainKHR(m_logicalDevice->GetDevice(), &createInfo, nullptr, &m_vkSwapChain));

	// save off values we'll reuse
	m_swapChainImageFormat = surfaceFormat.format;
	m_swapChainExtent = extent;

	// populate m_vkSwapChainImages
	vkGetSwapchainImagesKHR(m_logicalDevice->GetDevice(), m_vkSwapChain, &imageCount, nullptr);
	m_vkSwapChainImages.resize(imageCount);
	vkGetSwapchainImagesKHR(m_logicalDevice->GetDevice(), m_vkSwapChain, &imageCount, m_vkSwapChainImages.data());
}

void SwapChain::DoneSwapChain()
{
	vkDestroySwapchainKHR(m_logicalDevice->GetDevice(), m_vkSwapChain, nullptr);
}

void SwapChain::InitImageViews()
{
	m_swapChainImageViews.resize(m_vkSwapChainImages.size());

	for (size_t i = 0; i < m_vkSwapChainImages.size(); i++)
	{
		VkImage& image = m_vkSwapChainImages[i];
		ImageView& imageView = m_swapChainImageViews[i];

		imageView.Init(m_logicalDevice->GetDevice(), image, VK_IMAGE_VIEW_TYPE_2D, m_swapChainImageFormat, VK_IMAGE_ASPECT_COLOR_BIT, 1 /* 2 for stero */);
	}
}

void SwapChain::DoneImageViews()
{
	for (std::vector<ImageView>::iterator iter = m_swapChainImageViews.begin(); iter != m_swapChainImageViews.end(); ++iter)
		iter->Done(m_logicalDevice->GetDevice());
}

//
// FrameBuffers
//

void SwapChain::InitFrameBuffers(VkRenderPass renderPass, VkImageView depthImageView)
{
	m_vkSwapChainFramebuffers.resize(m_swapChainImageViews.size());

	for (size_t i = 0; i < m_swapChainImageViews.size(); i++)
	{
		std::array<VkImageView, 2> attachments =
		{
			m_swapChainImageViews[i].vkImageView,
			depthImageView
		};

		VkFramebufferCreateInfo framebufferInfo = {};
		framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
		framebufferInfo.renderPass = renderPass;
		framebufferInfo.attachmentCount = (uint32_t)attachments.size();
		framebufferInfo.pAttachments = attachments.data();
		framebufferInfo.width = m_swapChainExtent.width;
		framebufferInfo.height = m_swapChainExtent.height;
		framebufferInfo.layers = 1;

		VK_CHECK(vkCreateFramebuffer(m_logicalDevice->GetDevice(), &framebufferInfo, nullptr, &m_vkSwapChainFramebuffers[i]));
	}
}

void SwapChain::DoneFrameBuffers()
{
	for (std::vector<VkFramebuffer>::const_iterator iter = m_vkSwapChainFramebuffers.begin(); iter != m_vkSwapChainFramebuffers.end(); ++iter)
		vkDestroyFramebuffer(m_logicalDevice->GetDevice(), *iter, nullptr);
}

//
// Semaphores
// basic flow: 
// - get image from swap chain
// - execute command buffer with image as attachment in frame buffer
// - return image to swap chain for presentation
// all commands are async, so we need semaphores to control the flow

void SwapChain::InitSyncObjects()
{
	VkSemaphoreCreateInfo semaphoreInfo = {};
	semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

	VkFenceCreateInfo fenceInfo = {};
	fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
	fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

	m_vkImageAvailableSemaphore.resize(MaxFramesInFlight);
	m_vkRenderFinishedSemaphore.resize(MaxFramesInFlight);
	m_vkInFlightFences.resize(MaxFramesInFlight);

	for (int i = 0; i < MaxFramesInFlight; ++i)
	{
		VK_CHECK(vkCreateSemaphore(m_logicalDevice->GetDevice(), &semaphoreInfo, nullptr, &m_vkImageAvailableSemaphore[i]));
		VK_CHECK(vkCreateSemaphore(m_logicalDevice->GetDevice(), &semaphoreInfo, nullptr, &m_vkRenderFinishedSemaphore[i]));
		VK_CHECK(vkCreateFence(m_logicalDevice->GetDevice(), &fenceInfo, nullptr, &m_vkInFlightFences[i]));
	}
}

void SwapChain::DoneSyncObjects()
{
	for (int i = 0; i < MaxFramesInFlight; ++i)
	{
		vkDestroySemaphore(m_logicalDevice->GetDevice(), m_vkRenderFinishedSemaphore[i], nullptr);
		vkDestroySemaphore(m_logicalDevice->GetDevice(), m_vkImageAvailableSemaphore[i], nullptr);
		vkDestroyFence(m_logicalDevice->GetDevice(), m_vkInFlightFences[i], nullptr);
	}
}

void SwapChain::InitCommandBuffers(CommandPool* commandPool)
{
	size_t num = GetNum();
	assert(num);

	m_commandBuffers.resize(num);
	for (size_t i = 0; i < num; ++i)
		m_commandBuffers[i] = new CommandBuffer(m_logicalDevice->GetDevice(), commandPool->Get());
}

void SwapChain::DoneCommandBuffers()
{
	for (size_t i = 0; i < m_commandBuffers.size(); ++i)
		delete m_commandBuffers[i];
}
