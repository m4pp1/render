#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "System/Log.h"

#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Core/DebugUtil/Locators.h"
#include "RenderAPI/Core/DebugUtil/Text.h"
#include "RenderAPI/Core/DebugUtil/Line.h"
#include "RenderAPI/Core/DebugUtil/Sphere.h"
#include "RenderAPI/Core/DebugUtil/Options/DebugOptions.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Base/State/DepthStencilState.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/DeviceOptions.h"

#include "RenderAPI/Vulkan/Abstractions/VulkanCommon.h"
#include "RenderAPI/Vulkan/Abstractions/CommandPool.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/Image.h"
#include "RenderAPI/Vulkan/VulkanDeviceMaterial.h"

#include "Renderer/Resources/Resources.h" // DEP_TODO: 
#include "System/FileSystem.h"

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <chrono>

#pragma comment(lib, "vulkan-1.lib")

Vulkan gVulkan;

void Vulkan::Init(HWND hWnd)
{
    m_hWnd = hWnd;
    m_isRecording = false;

    m_windowSurface.Init(&m_instance, hWnd);
    m_foundPhysicalDevice = PhysicalDevice::Find(m_instance.Get(), m_windowSurface.Get());
    m_logicalDevice.Init(gVulkan.m_foundPhysicalDevice, &m_windowSurface, m_instance.ValidationLayersEnabled());
    m_swapChain.Init(m_foundPhysicalDevice, &m_logicalDevice, &m_windowSurface);

    m_mainCommandPool = new CommandPool(&gVulkan.m_logicalDevice, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT);
    m_tempCommandPool = new CommandPool(&gVulkan.m_logicalDevice, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT | VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT);
    m_tempCommandBuffer = new CommandBuffer(gVulkan.m_logicalDevice.GetDevice(), m_tempCommandPool->Get());
    InitSwapChain();
    InitUniformBuffers();
    InitDescriptorPool();
    InitDescriptorSets();
    InitCommandBuffers();

    MarkerInit();
}

void Vulkan::Wait()
{
    vkDeviceWaitIdle(gVulkan.m_logicalDevice.GetDevice());
}

void Vulkan::Done()
{
    DoneSwapChain();

    DoneDescriptorSets();
    DoneDescriptorPool();
    DoneUniformBuffers();
    delete m_tempCommandBuffer;
    delete m_tempCommandPool;
    delete m_mainCommandPool;

    m_swapChain.Done();
    m_logicalDevice.Done();
    m_windowSurface.Done();
}

void Vulkan::RecreateSwapChain()
{
#if 0 // idle while width|height is zero, this is impractical for me as i can't tick the wndproc
	SwapChainSupport swapChainSupport(m_foundPhysicalDevice, m_windowSurface);
	VkExtent2D extent = swapChainSupport.ChooseSwapExtent(m_hWnd);
	while (!extent.width || !extent.height)
	{

	}
#endif

	DoneCommandBuffers();
	DoneSwapChain();

	InitSwapChain();
	InitCommandBuffers();
}

void Vulkan::InitSwapChain()
{
    gVulkan.m_swapChain.InitDynamicResources();
	InitRenderPass();
	InitDescriptorSetLayout(); // doesn't strictly need re-creating, but is very coupled to InitGlobalPipelineLayout() anyway
	InitGlobalPipelineLayout();
	InitDepthResources();
    gVulkan.m_swapChain.InitFrameBuffers(m_renderPass, m_depthImageView.vkImageView);
}

void Vulkan::DoneSwapChain()
{
	vkDeviceWaitIdle(gVulkan.GetVkDevice());

	// SyncObjects and CommandPool can remain
    gVulkan.m_swapChain.DoneFrameBuffers();
	DoneDepthResources();
	DoneGlobalPipelineLayout();
	DoneDescriptorSetLayout(); // doesn't strictly need re-creating, but is very coupled to InitGlobalPipelineLayout() anyway
	DoneRenderPass();
    gVulkan.m_swapChain.DoneDynamicResources();
}

//
//
//

void Vulkan::InitDepthResources()
{
    VkImageAspectFlagBits aspectFlags = (VkImageAspectFlagBits)(VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT);

    VkExtent2D vkExtent = gVulkan.m_swapChain.GetExtent();
	assert(vkExtent.width);
	m_depthImage.InitDepthBuffer(
		&gVulkan.m_logicalDevice,
		vkExtent.width,
		vkExtent.height);
	m_depthImageView.Init(
        gVulkan.GetVkDevice(),
		m_depthImage.vkImage,
		VK_IMAGE_VIEW_TYPE_2D,
		Image::sDepthFormat,
        aspectFlags);

	// seems weird
	m_tempCommandBuffer->Begin(true);
	m_depthImage.TransitionImageLayout(m_tempCommandBuffer->Get(), 1, Image::sDepthFormat, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, aspectFlags);
	m_tempCommandBuffer->End();

	Queue* queue = gVulkan.GetQueue();
	queue->Submit(m_tempCommandBuffer->Get());
	queue->Wait();
}

void Vulkan::DoneDepthResources()
{
	m_depthImageView.Done(GetVkDevice());
	m_depthImage.Done(&m_logicalDevice);
}

//
// RenderPass
//

void Vulkan::InitRenderPass()
{
	// sub-passes
	// "subsequent rendering operations that depend on the contents of framebuffers in previous passes, for example a sequence of post-processing effects that are applied one after another.
	//  If you group these rendering operations into one render pass, then Vulkan is able to reorder the operations and conserve memory bandwidth for possibly better performance. 
	//  For our very first triangle, however, we'll stick to a single subpass."
	// sub-passes allow us to reuse the buffer and offer better performance than separate passes
	VkAttachmentReference colorAttachmentRef = {};
	colorAttachmentRef.attachment = 0; // attachment index
	colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; // which layout to have during a subpass that uses this reference

	VkAttachmentReference depthAttachmentRef = {};
	depthAttachmentRef.attachment = 1;
	depthAttachmentRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

	VkSubpassDescription subpass = {};
	subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS; // _COMPUTE is another option

    // these attachments are the targets we'll write to in the fragment shader "layout(location = 0) out vec4 outColor"
    // other attachments
    // - pResolveAttachments: multisample
    // - pDepthStencilAttachment: depth stencil
    // - pPreserveAttachments: unused by this subpass, needs preserving
	subpass.colorAttachmentCount = 1;
	subpass.pColorAttachments = &colorAttachmentRef;
	subpass.pDepthStencilAttachment = &depthAttachmentRef;

	// subpass dependencies (ie. dependencies between subpasses)
	VkSubpassDependency dependency = {};
	dependency.srcSubpass = VK_SUBPASS_EXTERNAL; // dependency index (or magic value indicating implicit subpass before/after the render pass)
	dependency.dstSubpass = 0; // first sub-pass

	dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; // wait for swap chain to finish reading image
	dependency.srcAccessMask = 0;

	dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; // operations which should wait on this. prevent transition happening until necessary
	dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

	// render pass
	VkAttachmentDescription colorAttachment = {};
	colorAttachment.format = m_swapChain.GetFormat();
	colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT; // no multisample

	// colour and depth
	colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; // clear values on load (can likely avoid on some passes)
	colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE; // ?

	// TODO: stencil
	colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
	colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;

	colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; // layout the image will have before the render pass begins (undefined, as we clear it)
	colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR; // layout to automatically transition to when the render pass finishes (present, as we'll present it to swap chain afterwards)

	VkAttachmentDescription depthAttachment = {};
	depthAttachment.format = Image::sDepthFormat;
	depthAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
	depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
	depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;			// reckless
	depthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;	// reckless
	depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;	// reckless
	depthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	depthAttachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

	std::array<VkAttachmentDescription, 2> attachments = { colorAttachment, depthAttachment };

	VkRenderPassCreateInfo renderPassInfo = {};
	renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
	renderPassInfo.attachmentCount = (uint32_t)attachments.size();
	renderPassInfo.pAttachments = attachments.data();
	renderPassInfo.subpassCount = 1;
	renderPassInfo.pSubpasses = &subpass;
	renderPassInfo.dependencyCount = 1;
	renderPassInfo.pDependencies = &dependency;

	VkResult result = vkCreateRenderPass(GetVkDevice(), &renderPassInfo, nullptr, &m_renderPass);
	assert(result == VK_SUCCESS);
}

void Vulkan::DoneRenderPass()
{
	vkDestroyRenderPass(GetVkDevice(), m_renderPass, nullptr);
}

//
// DescriptorSetLayout: effectively part of of GraphicsPipeline, describing its descriptor inputs.
// however, it's also used as input to the DescriptorSet
//

void Vulkan::InitDescriptorSetLayout()
{
    // DescriptorSet_Global
	{
		DescriptorSetLayout::Bindings bindings;

        bindings.AddUniformBuffers(GlobalDescriptorSetBinding_VertGlobalUniforms,   1, VkShaderStageFlagBits(VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT));
        bindings.AddUniformBuffers(GlobalDescriptorSetBinding_ObjectMatrixUniforms, 1, VK_SHADER_STAGE_VERTEX_BIT);

		m_descriptorSetLayout[DescriptorSet_Global].Init(GetVkDevice(), bindings);
	}

    // DescriptorSet_Material
	// the intention is that m_materialDescriptorSetLayout is compatible with all material types
	// so this holds the maximum amount of bindings we could ever need
	{
		DescriptorSetLayout::Bindings bindings;

        #if 0 // add multiple descriptors, but at a fixed index: produces errors
        bindings.AddSamplerLayouts(MaterialDescriptorSetBinding_FragDiffuse, MaxMaterialSamplers_Frag, VK_SHADER_STAGE_FRAGMENT_BIT);
        #else // add a descriptor per binding index, starting at MaterialDescriptorSetBinding_FragDiffuse
        for(size_t i = 0; i < MaxMaterialSamplers_Frag; ++i)
		    bindings.AddSamplerLayouts(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + (int)i, 1, VK_SHADER_STAGE_FRAGMENT_BIT);
        #endif

        for (size_t i = 0; i < MaxMaterialUniformBuffers_Vert; ++i)
            bindings.AddUniformBuffers(MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer + (int)i, 1, VK_SHADER_STAGE_FRAGMENT_BIT);

        for (size_t i = 0; i < MaxMaterialUniformBuffers_Frag; ++i)
            bindings.AddUniformBuffers(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + (int)i, 1, VK_SHADER_STAGE_FRAGMENT_BIT);

		m_descriptorSetLayout[DescriptorSet_Material].Init(GetVkDevice(), bindings);
	}

    // DescriptorSet_Lighting
    {
        DescriptorSetLayout::Bindings bindings;

        bindings.AddUniformBuffers(LightingDescriptorSetBinding_LightingUniforms, 1, VK_SHADER_STAGE_FRAGMENT_BIT);

        m_descriptorSetLayout[DescriptorSet_Lighting].Init(GetVkDevice(), bindings);
    }
}

void Vulkan::DoneDescriptorSetLayout()
{
    for(size_t i = 0; i < num_DescriptorSet; ++i)
	    m_descriptorSetLayout[i].Done(GetVkDevice());
}

//
// UniformBuffers: largely recycling Buffer here.
// note: 
// - we've chosen HOST_VISIBLE which is slow, but i guess easier to map.
// - we /may/ be better off avoiding this, and writing via staging & command buffer instead
// - or vkCmdUpdateBuffers() "The source data is copied from the user pointer to the command buffer when the command is called"
//   but "is only allowed outside of a render pass"
// - or using push constants, which seem to have limited size
//

void Vulkan::InitUniformBuffers()
{
	size_t numSwapIndex = m_swapChain.GetNum();

    m_vertGlobalUniformChain.Init(&m_logicalDevice, numSwapIndex);
    m_lightingGlobalUniformChain.Init(&m_logicalDevice, numSwapIndex);
    static_assert(sizeof(PerObjectData) * MaxObjectsPerScene <= 65536, "exceeded UBO size, consider SSBO or adjust constants");
    m_objectMatrixUniforms.Init(&m_logicalDevice, numSwapIndex, sizeof(PerObjectData) * MaxObjectsPerScene);
}

void Vulkan::DoneUniformBuffers()
{
    m_vertGlobalUniformChain.Done(&m_logicalDevice);
    m_lightingGlobalUniformChain.Done(&m_logicalDevice);
    m_objectMatrixUniforms.Done(&m_logicalDevice);
}

//
// DescriptorPool (to hold our descriptors)
// https://github.com/SaschaWillems/Vulkan/blob/master/examples/triangle/triangle.cpp suggests we can get away with a single descriptor pool
// to "tell the API the number of max. requested descriptors per type", which sounds less annoying.
//

void Vulkan::InitDescriptorPool()
{
	size_t numSwapIndex = m_swapChain.GetNum();

    // DescriptorSet_Global
	{
		DescriptorPool::PoolSizes poolSizes(numSwapIndex);
		poolSizes.AddUniformBuffers(num_GlobalDescriptorSetBinding);

        m_descriptorPool[DescriptorSet_Global].Init(GetVkDevice(), poolSizes, numSwapIndex * 1);
	}

    // DescriptorSet_Material
	{
		DescriptorPool::PoolSizes poolSizes(numSwapIndex);
        poolSizes.AddUniformBuffers(MaxMaterials * MaxMaterialUniformBuffers_Total);    // per material: MaxMaterialUniformBuffers_Total uniform buffers (*numSwapImage?)
		poolSizes.AddSamplerLayouts(MaxMaterials * MaxMaterialSamplers_Total);          // per material: MaxMaterialSamplers_Total samplers

        m_descriptorPool[DescriptorSet_Material].Init(GetVkDevice(), poolSizes, numSwapIndex * MaxMaterials);
	}

    // DescriptorSet_Lighting
    {
        DescriptorPool::PoolSizes poolSizes(numSwapIndex);
        poolSizes.AddUniformBuffers(num_LightingDescriptorSetBinding);

        m_descriptorPool[DescriptorSet_Lighting].Init(GetVkDevice(), poolSizes, numSwapIndex * 1);
    }
}

void Vulkan::DoneDescriptorPool()
{
    for (size_t i = 0; i < num_DescriptorSet; ++i)
        m_descriptorPool[i].Done(GetVkDevice());
}

//
// DescriptorSets (nb. freed with descriptor pool)
// these are all the 'uniform + texture' inputs to a GraphicsPipeline
//

void Vulkan::InitDescriptorSets()
{
	VkDevice vkLogicalDevice = GetVkDevice();
	size_t numSwapImages = m_swapChain.GetNum();

    // DescriptorSet_Global
    // - for each swapImage: bind in each uniform buffer at its appropriate index
	{
        DescriptorSets descriptorSetIndex = DescriptorSet_Global;
        DescriptorSetChain& descriptorSetChain = m_globalDescriptorSetChain;

        descriptorSetChain.Init(vkLogicalDevice, m_descriptorSetLayout[descriptorSetIndex].Get(), m_descriptorPool[descriptorSetIndex].Get(), numSwapImages);

		for (size_t i = 0; i < numSwapImages; i++)
		{
            DescriptorSetChain::DescriptorWrites descriptorWrites(descriptorSetChain.m_descriptorSets[i]);
            m_vertGlobalUniformChain.AddDescriptorWrite(descriptorWrites, GlobalDescriptorSetBinding_VertGlobalUniforms, i);
            m_objectMatrixUniforms.AddDescriptorWrite(descriptorWrites, GlobalDescriptorSetBinding_ObjectMatrixUniforms, i);

            descriptorSetChain.Write(vkLogicalDevice, descriptorWrites);
		}
	}

    // DescriptorSet_Material is handled in VulkanMaterial.h

    // DescriptorSet_Lighting
    // - for each swapImage: bind in each uniform buffer at its appropriate index
    {
        DescriptorSets descriptorSetIndex = DescriptorSet_Lighting;
        DescriptorSetChain& descriptorSetChain = m_lightingDescriptorSetChain;

        descriptorSetChain.Init(vkLogicalDevice, m_descriptorSetLayout[descriptorSetIndex].Get(), m_descriptorPool[descriptorSetIndex].Get(), numSwapImages);

        for (size_t i = 0; i < numSwapImages; i++)
        {
            DescriptorSetChain::DescriptorWrites descriptorWrites(descriptorSetChain.m_descriptorSets[i]);
            m_lightingGlobalUniformChain.AddDescriptorWrite(descriptorWrites, LightingDescriptorSetBinding_LightingUniforms, i);

            descriptorSetChain.Write(vkLogicalDevice, descriptorWrites);
        }
    }
}

void Vulkan::DoneDescriptorSets()
{
}

//
// all GraphicsPipelines need to have an associated PipelineLayout,
// this describes the descriptor layouts used by the pipeline.
// 
// for an easy life i'll just make one PipelineLayout with enough space to cover
// - some global data
// - some per-material data
// - some push constants
// and use it for everything
//

void Vulkan::InitGlobalPipelineLayout()
{
	std::array<VkDescriptorSetLayout, num_DescriptorSet> setLayouts =
	{
		m_descriptorSetLayout[DescriptorSet_Global].Get(),
        m_descriptorSetLayout[DescriptorSet_Material].Get(),
        m_descriptorSetLayout[DescriptorSet_Lighting].Get(),
	};
    for (int i = 0; i < num_DescriptorSet; ++i)
        assert(setLayouts[i]);

	VkPipelineLayoutCreateInfo pipelineLayoutInfo = {};
	pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	pipelineLayoutInfo.setLayoutCount = (uint32_t)setLayouts.size();
	pipelineLayoutInfo.pSetLayouts = setLayouts.data();

    // pushConstants: these are reset per pass and seem to be for high-frequency (eg. per model) change data
    // we get a guaranteed minimum 128 bytes (so i'd thought fade, but possibly model matrix too)
    std::array<VkPushConstantRange, 1> ranges =
	{
		{
            PushConstantsStageMask,
			0,
			sizeof(PushConstants)
		}
	};
	pipelineLayoutInfo.pushConstantRangeCount = (uint32_t)ranges.size();
	pipelineLayoutInfo.pPushConstantRanges = ranges.data();

	VkResult result = vkCreatePipelineLayout(GetVkDevice(), &pipelineLayoutInfo, nullptr, &m_globalPipelineLayout);
	assert(result == VK_SUCCESS);
}

void Vulkan::DoneGlobalPipelineLayout()
{
	vkDestroyPipelineLayout(GetVkDevice(), m_globalPipelineLayout, nullptr);
}

//
// CommandBuffer (these reference a VkFrameBuffer, so we need multiple ones)
//

void Vulkan::InitCommandBuffers()
{
	m_swapChain.InitCommandBuffers(m_mainCommandPool);
}

void Vulkan::DoneCommandBuffers()
{
	m_swapChain.DoneCommandBuffers();
}

void Vulkan::BeginRecordCommandBuffer(CommandBuffer* commandBuffer, VkFramebuffer vkFramebuffer)
{
    m_isRecording = true;

    MatrixBeginFrame(commandBuffer);

    commandBuffer->Begin(false);

	// start render pass
	VkRenderPassBeginInfo renderPassInfo = {};
	renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
	renderPassInfo.renderPass = m_renderPass;
	renderPassInfo.framebuffer = vkFramebuffer;

	renderPassInfo.renderArea.offset = { 0, 0 };
	renderPassInfo.renderArea.extent = m_swapChain.GetExtent();

	std::array<VkClearValue, 2> clearValues = {};
    clearValues[0].color = { Device::s_clearColour[0], Device::s_clearColour[1], Device::s_clearColour[2], Device::s_clearColour[3] };
	clearValues[1].depthStencil = { 1.0f, 0 };

	renderPassInfo.clearValueCount = (uint32_t)clearValues.size();
	renderPassInfo.pClearValues = clearValues.data(); // values for VK_ATTACHMENT_LOAD_OP_CLEAR

	commandBuffer->BeginPass(renderPassInfo);
}

void Vulkan::EndRecordCommandBuffer(CommandBuffer* commandBuffer)
{
	commandBuffer->EndPass();

    MatrixEndFrame(commandBuffer);

	commandBuffer->End();

    m_isRecording = false;
}

//
// Draw
//

void Vulkan::BeginFrame()
{
    VkResult result;

    // cpu/gpu sync
    m_swapChain.Sync();

    // get an image from the swap chain
    uint32_t imageIndex;
    result = m_swapChain.Acquire(imageIndex);

    if (result == VK_ERROR_OUT_OF_DATE_KHR)
    {
        RecreateSwapChain();
        return;
    }
    else
        assert(result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR);

    CommandBuffer* commandBuffer = m_swapChain.GetCommandBuffers()[imageIndex];

    // save for Present()
    m_acquiredImageIndex = imageIndex;
    m_currCommandBuffer = commandBuffer;

    // slightly gratuitous but avoids figuring out which materials are in the scene in advance
    for (VulkanMaterial* material : m_allMaterials)
        material->UploadIfDirty(&m_logicalDevice, imageIndex);

    BeginRecordCommandBuffer(
        commandBuffer,
        m_swapChain.GetFrameBuffer(imageIndex));
}

void Vulkan::Present(bool isQuitting)
{
    EndRecordCommandBuffer(m_currCommandBuffer);

    if (isQuitting)
        return; // abort before the submit, it'll just fail anyway

    VkResult result = m_swapChain.Submit(m_acquiredImageIndex, m_currCommandBuffer->Get());

    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || m_frameBufferResized)
    {
        m_frameBufferResized = false;
        RecreateSwapChain();
    }
    else
        assert(result == VK_SUCCESS);

    m_swapChain.NextFrame();

    m_currCommandBuffer = nullptr;
}

//
// Matrix
//

void Vulkan::MatrixBeginFrame(CommandBuffer* commandBuffer)
{
    m_nextObjectIndex = 0;

    // we have a separate uniform buffer per swap image, so we can safely modify it
    m_mappedObjectData = (PerObjectData*)m_objectMatrixUniforms.MapStagingBuffer(&m_logicalDevice);
}

void Vulkan::MatrixEndFrame(CommandBuffer* commandBuffer)
{
    m_objectMatrixUniforms.UnmapStagingBuffer(&m_logicalDevice);
    // explicitly immediately upload the current contents of the cb to the uniform buffer
    // as we will change it on subsequent frames
    m_objectMatrixUniforms.CopyStagingToLive(&m_logicalDevice, m_tempCommandBuffer, m_acquiredImageIndex, true);

    m_mappedObjectData = nullptr;
}

//
// Debug Markers
//

void Vulkan::MarkerInit()
{
    VkDevice vkDevice = GetVkDevice();
    m_markerBeginFunc = (PFN_vkCmdDebugMarkerBeginEXT)vkGetDeviceProcAddr(vkDevice, "vkCmdDebugMarkerBeginEXT");
    m_markerEndFunc = (PFN_vkCmdDebugMarkerEndEXT)vkGetDeviceProcAddr(vkDevice, "vkCmdDebugMarkerEndEXT");
}

void Vulkan::MarkerBegin(const char* text)
{
    if (m_markerBeginFunc)
    {
        VkDebugMarkerMarkerInfoEXT markerInfo = {}; // conveniently initialises color to 0 'ignored'
        markerInfo.sType = VK_STRUCTURE_TYPE_DEBUG_MARKER_MARKER_INFO_EXT;
        markerInfo.pMarkerName = text;

        m_markerBeginFunc(m_currCommandBuffer->Get(), &markerInfo);
    }
}

void Vulkan::MarkerEnd()
{
    if (m_markerEndFunc)
    {
        m_markerEndFunc(m_currCommandBuffer->Get());
    }
}
