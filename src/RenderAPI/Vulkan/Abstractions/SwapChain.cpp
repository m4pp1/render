#include "stdafx.h"
#include "SwapChain.h"
#include "SwapChainSupport.h"
#include "LogicalDevice.h" // only needed for handle
#include "WindowSurface.h" // only needed for handle
#include "CommandPool.h" // only needed for handle
#include "CommandBuffer.h"
#include "VulkanDebug.h"

// - value from https://vulkan-tutorial.com/en/Drawing_a_triangle/Drawing/Frames_in_flight
//   where there is considerable debate in the comments about whether it should be the swapchain count instead.
//   afaics we risk stalling if it's lower, but will use more memory (which is considerable at 4k, see USE_BUFFER_PER_SWAP_INDEX comment)
// - sascha's samples do allocate 'per_frame' data for each though, it allocates one per the 'image_count' output of vkGetSwapchainImagesKHR()
//   https://github.com/KhronosGroup/Vulkan-Samples/blob/60de2f09864f5cae0110de29b77bedce025a8fb1/samples/api/hello_triangle_1_3/hello_triangle_1_3.cpp#L854
static const int MaxFramesInFlight = 2;

// purely for flow debugging, this will break things
//#define DEBUG_SKIP_COPY

// dangerous: don't wait for fences, will break all kinds of things but will run flat out (?). needs validation disabled.
//#define DEBUG_NO_FENCES

SwapChain::SwapChain()
	: m_vkPhysicalDevice(nullptr)
	, m_logicalDevice(nullptr)
	, m_windowSurface(nullptr)
    , m_vkSwapChain(nullptr)
	, m_inFlightFrame(0)
{
}

void SwapChain::Init(VkPhysicalDevice physicalDevice, LogicalDevice* logicalDevice, WindowSurface* windowSurface)
{
    m_vkPhysicalDevice = physicalDevice;
    m_logicalDevice = logicalDevice;
    m_windowSurface = windowSurface;
    m_inFlightFrame = 0;
    m_vkSwapChain = nullptr;

    InitSyncObjects(logicalDevice);
}

void SwapChain::Done()
{
	//Cleanup(); << cleanup should have already been called externally
	DoneSyncObjects();
}

void SwapChain::Sync()
{
#ifdef DEBUG_NO_FENCES
#else
	vkWaitForFences(m_logicalDevice->GetDevice(), 1, &m_inFlightData[m_inFlightFrame].m_vkFence, VK_TRUE, std::numeric_limits<uint64_t>::max());
#endif
}

VkResult SwapChain::Acquire(uint32_t& imageIndex)
{
	return vkAcquireNextImageKHR(
		m_logicalDevice->GetDevice(),
		m_vkSwapChain,
		std::numeric_limits<uint64_t>::max(), // timeout (none)
        m_inFlightData[m_inFlightFrame].m_vkImageAvailableSemaphore, VK_NULL_HANDLE, // signalled when presentation has finished using image
		&imageIndex);
}

VkResult SwapChain::Submit(uint32_t imageIndex)
{
    SwapIndexData& swapIndexData = m_swapIndexData[imageIndex];
    InFlightData& inFlightData = m_inFlightData[m_inFlightFrame];

    // reset the fence, we've already waited on this fence in Sync()
#ifdef DEBUG_NO_FENCES
    VkFence renderFinishedFence = 0;
#else
    VkFence renderFinishedFence = inFlightData.m_vkFence;
    vkResetFences(m_logicalDevice->GetDevice(), 1, &renderFinishedFence);
#endif

    // semaphores
	VkSemaphore imageAvailableSemaphore = inFlightData.m_vkImageAvailableSemaphore;
    VkSemaphore copyCompletedSemaphore  = inFlightData.m_vkCopyCompletedSemaphore;
    VkSemaphore renderFinishedSemaphore = inFlightData.m_vkRenderFinishedSemaphore;

    // queue the copy command buffer
#ifdef DEBUG_SKIP_COPY
#else
    {
        VkSubmitInfo submitInfo = {};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

        // pre: wait for imageAvailableSemaphore
        VkSemaphore waitSemaphores[] = { imageAvailableSemaphore };
        VkPipelineStageFlags waitStages[] = { VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };
        submitInfo.waitSemaphoreCount = 1;
        submitInfo.pWaitSemaphores = waitSemaphores; // semaphore to wait on before executaion
        submitInfo.pWaitDstStageMask = waitStages;   // what specifically to wait for for this semaphore

        // main: use m_copyCommandBuffer
        VkCommandBuffer cmdBuffer = swapIndexData.m_copyCommandBuffer->Get();
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &cmdBuffer;

        // post: signal copyCompletedSemaphore
        submitInfo.pSignalSemaphores = &copyCompletedSemaphore;
        submitInfo.signalSemaphoreCount = 1;

        // submit without fence signal
        m_logicalDevice->GetQueue()->Submit(submitInfo);
    }
#endif

    // queue the main command buffer
    {
        VkSubmitInfo submitInfo = {};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

        // pre: wait for copyCompletedSemaphore
#ifdef DEBUG_SKIP_COPY
        VkSemaphore waitSemaphores[] = { imageAvailableSemaphore };
        VkPipelineStageFlags waitStages[] = { VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };
#else
        VkSemaphore waitSemaphores[] = { copyCompletedSemaphore };
        //VkPipelineStageFlags waitStages[] = { VK_PIPELINE_STAGE_ALL_COMMANDS_BIT }; // we just want to wait for the semaphore. is this valid?
        VkPipelineStageFlags waitStages[] = { VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT }; // made UNASSIGNED-BestPractices-pipeline-stage-flags happier (TODO: de-hack)
#endif
        submitInfo.waitSemaphoreCount = 1;
        submitInfo.pWaitSemaphores = waitSemaphores;
        submitInfo.pWaitDstStageMask = waitStages;

        // main: use m_renderCommandBuffer
        VkCommandBuffer cmdBuffer = swapIndexData.m_renderCommandBuffer->Get();
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &cmdBuffer;

        // post: signal renderFinishedSemaphore
        submitInfo.pSignalSemaphores = &renderFinishedSemaphore;
        submitInfo.signalSemaphoreCount = 1;

        // also signal renderFinishedFence (once command buffer execution completed)
        m_logicalDevice->GetQueue()->Submit(
            submitInfo,
            renderFinishedFence);
    }

	// queue the present
	// - pre: wait for renderFinishedSemaphore
	return m_logicalDevice->GetQueue()->Present(
		renderFinishedSemaphore,
		m_vkSwapChain,
		imageIndex);
}

void SwapChain::NextFrame()
{
	m_inFlightFrame = (m_inFlightFrame + 1) % MaxFramesInFlight;
}

void SwapChain::InitSwapChain(LogicalDevice* logicalDevice)
{
	SwapChainSupport swapChainSupport(m_vkPhysicalDevice, m_windowSurface->Get());
    const bool useSRGBPresent = logicalDevice->GetSRGBFlags().m_present;

	VkSurfaceFormatKHR surfaceFormat = swapChainSupport.FindBestFormat(useSRGBPresent); // could likely hardcode
	VkPresentModeKHR presentMode = swapChainSupport.FindBestPresentMode(); // could likely hardcode
	VkExtent2D extent = swapChainSupport.ChooseSwapExtent(m_windowSurface->GetSetupParam());

    const VkSurfaceCapabilitiesKHR& capabilities = swapChainSupport.GetCapabilities();

#if 0 // #ROTATE_FIX
    // https://android-developers.googleblog.com/2020/02/handling-device-orientation-efficiently.html
    if (capabilities.currentTransform & VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR ||
        capabilities.currentTransform & VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR)
    {
        // Swap to get identity width and height
        std::swap(extent.width, extent.height);
    }
#endif

	uint32_t imageCount = capabilities.minImageCount + 1;
	if (capabilities.maxImageCount > 0 && imageCount > capabilities.maxImageCount)
	{
		imageCount = capabilities.maxImageCount;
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

#if 0//def ANDROID // allow rotation, ie. when the phone is rotated we'd like to keep the top at the rotated top. however: this returns VK_SUBOPTIMAL_KHR constantly
    createInfo.preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
#else
	createInfo.preTransform = capabilities.currentTransform;
#endif

	if (capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)
    {
        createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    }
	else // my android device doesn't support alpha_opaque, fallback
    {
	    assert(capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR);
        createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
    }

	createInfo.presentMode = presentMode;
	createInfo.clipped = VK_TRUE;

    VkSwapchainKHR oldSwapChain = m_vkSwapChain;
    createInfo.oldSwapchain = oldSwapChain;

	VK_CHECK(vkCreateSwapchainKHR(m_logicalDevice->GetDevice(), &createInfo, nullptr, &m_vkSwapChain));

    if (oldSwapChain)
        vkDestroySwapchainKHR(m_logicalDevice->GetDevice(), oldSwapChain, nullptr);

	// save off values we'll reuse
	m_swapChainImageFormat = surfaceFormat.format;
	m_swapChainExtent = extent;
	m_swapChainTransform = capabilities.currentTransform;

	// populate m_vkSwapChainImages
    std::vector<VkImage> vkSwapChainImages;
	vkGetSwapchainImagesKHR(m_logicalDevice->GetDevice(), m_vkSwapChain, &imageCount, nullptr);
	vkSwapChainImages.resize(imageCount);
	vkGetSwapchainImagesKHR(m_logicalDevice->GetDevice(), m_vkSwapChain, &imageCount, vkSwapChainImages.data());

    m_swapIndexData.resize(imageCount);
    for (size_t swapIndex = 0; swapIndex < imageCount; ++swapIndex)
    {
        char name[256];
        sprintf(name, "swap%d", (int)swapIndex);

        VulkanDebug::SetObjectName(VK_OBJECT_TYPE_IMAGE, (uint64_t)vkSwapChainImages[swapIndex], name);

        m_swapIndexData[swapIndex].m_vkSwapChainImage = vkSwapChainImages[swapIndex];
    }
}

void SwapChain::DoneSwapChain()
{
	vkDestroySwapchainKHR(m_logicalDevice->GetDevice(), m_vkSwapChain, nullptr);
}

//
// Semaphores
// basic flow: 
// - get image from swap chain
// - execute command buffer with image as attachment in frame buffer
// - return image to swap chain for presentation
// all commands are async, so we need semaphores to control the flow

void SwapChain::InitSyncObjects(LogicalDevice* logicalDevice)
{
	VkSemaphoreCreateInfo semaphoreInfo = {};
	semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

	VkFenceCreateInfo fenceInfo = {};
	fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
	fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    m_inFlightData.resize(MaxFramesInFlight);

	for (int i = 0; i < MaxFramesInFlight; ++i)
	{
        InFlightData& inFlightData = m_inFlightData[i];
        char name[256];

        sprintf(name, "sema-imageAvailable%d", i);
		VK_CHECK(vkCreateSemaphore(m_logicalDevice->GetDevice(), &semaphoreInfo, nullptr, &inFlightData.m_vkImageAvailableSemaphore));
        VulkanDebug::SetObjectName(VK_OBJECT_TYPE_SEMAPHORE,  (uint64_t)inFlightData.m_vkImageAvailableSemaphore, name);

        sprintf(name, "sema-copyCompleted%d", i);
        VK_CHECK(vkCreateSemaphore(m_logicalDevice->GetDevice(), &semaphoreInfo, nullptr, &inFlightData.m_vkCopyCompletedSemaphore));
        VulkanDebug::SetObjectName(VK_OBJECT_TYPE_SEMAPHORE,  (uint64_t)inFlightData.m_vkCopyCompletedSemaphore, name);

        sprintf(name, "sema-renderFinished%d", i);
        VK_CHECK(vkCreateSemaphore(m_logicalDevice->GetDevice(), &semaphoreInfo, nullptr, &inFlightData.m_vkRenderFinishedSemaphore));
        VulkanDebug::SetObjectName(VK_OBJECT_TYPE_SEMAPHORE,  (uint64_t)inFlightData.m_vkRenderFinishedSemaphore, name);

        sprintf(name, "fence%d", i);
        VK_CHECK(vkCreateFence(m_logicalDevice->GetDevice(), &fenceInfo, nullptr, &inFlightData.m_vkFence));
        VulkanDebug::SetObjectName(VK_OBJECT_TYPE_FENCE, (uint64_t)inFlightData.m_vkFence, name);
    }
}

void SwapChain::DoneSyncObjects()
{
	for(InFlightData& inFlightData : m_inFlightData)
	{
		vkDestroySemaphore(m_logicalDevice->GetDevice(), inFlightData.m_vkRenderFinishedSemaphore, nullptr);
        vkDestroySemaphore(m_logicalDevice->GetDevice(), inFlightData.m_vkCopyCompletedSemaphore, nullptr);
        vkDestroySemaphore(m_logicalDevice->GetDevice(), inFlightData.m_vkImageAvailableSemaphore, nullptr);
		vkDestroyFence(m_logicalDevice->GetDevice(), inFlightData.m_vkFence, nullptr);
	}
}

void SwapChain::InitCommandBuffers(LogicalDevice* logicalDevice, CommandPool* commandPool)
{
	size_t num = GetNum();
	assert(GetNum());

    for(size_t swapIndex = 0; swapIndex < num; ++swapIndex)
    {
        SwapIndexData& swapIndexData = m_swapIndexData[swapIndex];
        char name[256];

        sprintf(name, "copyCmdBuf%d", (int)swapIndex);
        swapIndexData.m_copyCommandBuffer = new CommandBuffer(m_logicalDevice->GetDevice(), commandPool->Get());
        VulkanDebug::SetObjectName(VK_OBJECT_TYPE_COMMAND_BUFFER, (uint64_t)swapIndexData.m_copyCommandBuffer->Get(), name);

        sprintf(name, "mainCmdBuf%d", (int)swapIndex);
        swapIndexData.m_renderCommandBuffer = new CommandBuffer(m_logicalDevice->GetDevice(), commandPool->Get());
        VulkanDebug::SetObjectName(VK_OBJECT_TYPE_COMMAND_BUFFER, (uint64_t)swapIndexData.m_renderCommandBuffer->Get(), name);
    }
}

void SwapChain::DoneCommandBuffers()
{
    for (SwapIndexData& swapIndexData : m_swapIndexData)
    {
        delete swapIndexData.m_copyCommandBuffer;
        delete swapIndexData.m_renderCommandBuffer;
    }
}
