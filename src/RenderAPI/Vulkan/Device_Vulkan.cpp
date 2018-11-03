#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "System/Log.h"

#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Core/Debug/Locators.h"
#include "RenderAPI/Core/Debug/Text.h"
#include "RenderAPI/Core/Debug/Line.h"
#include "RenderAPI/Core/Debug/Sphere.h"
#include "RenderAPI/Core/Debug/Options/DebugOptions.h"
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
#include "RenderAPI/Vulkan/Abstractions/Instance.h"
#include "RenderAPI/Vulkan/Abstractions/WindowSurface.h"
#include "RenderAPI/Vulkan/Abstractions/PhysicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/SwapChain.h"
#include "RenderAPI/Vulkan/Abstractions/CommandPool.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Components/Types/VulkanVertexLayout.h"

#include "Renderer/Material/GenericMaterial.h" // DEP_TODO: 
#include "Renderer/Resources/Resources.h" // DEP_TODO: 
#include "System/FileSystem.h"

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <chrono>

#pragma comment(lib, "vulkan-1.lib")

Device::Device(HWND hWnd, const unsigned int width, const unsigned int height, const LightingConfig& lightingConfig)
	// common stuff
	: m_width(width)
	, m_height(height)
	, m_lightingConfig(lightingConfig)
	, m_activeCamera(NULL)
	//, m_mainDepthStencilTexture(NULL)
	//, m_annotation(NULL)
	, m_mainDeferredLighting(NULL)
	, m_frameViewVars(NULL)
	, m_debugWireframe(false)
	// vulkan
	, m_hWnd(hWnd)
	, m_frameBufferResized(false)
	, m_foundPhysicalDevice(VK_NULL_HANDLE)
	, m_currCommandBuffer(nullptr)
    , m_mappedObjectData(nullptr)
{
	assert(!sm_device);
	sm_device = this;

	m_instance = new Instance();
	m_windowSurface = new WindowSurface(m_instance, hWnd);
	m_foundPhysicalDevice = PhysicalDevice::Find(m_instance->Get(), m_windowSurface->Get());
	m_logicalDevice = new LogicalDevice(m_foundPhysicalDevice, m_windowSurface, m_instance->ValidationLayersEnabled());
	m_swapChain = new SwapChain(m_foundPhysicalDevice, m_logicalDevice, m_windowSurface);

	m_mainCommandPool = new CommandPool(m_logicalDevice, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT);
	m_tempCommandPool = new CommandPool(m_logicalDevice, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT | VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT);
	m_tempCommandBuffer = new CommandBuffer(m_logicalDevice->GetDevice(), m_tempCommandPool->Get());
	InitSwapChain();
	InitUniformBuffers();
	InitDescriptorPool();
	InitDescriptorSets();
	InitCommandBuffers();

    m_stagingBuffer.vkBuffer = nullptr;

	// generic stuff....
	InitCommon();

/*
	Locators::Init(this);
	Text::Init(this);
	Line::Init(this);
	Sphere::Init(this);

	m_defaultViewVars.m_isClippingPass = false;
	m_defaultViewVars.m_deferredLighting = m_mainDeferredLighting;
	m_defaultViewVars.m_renderTargetTexture = NULL;
//	m_defaultViewVars.m_depthStencilTexture = m_mainDepthStencilTexture;
	m_frameViewVars = &m_defaultViewVars; // startup fudge
*/

    Text::Init(this); // TODO: move to common code
}

Device::~Device()
{
	vkDeviceWaitIdle(m_logicalDevice->GetDevice());

    Text::Done(); // TODO: move to common code

	DoneCommon();

	DoneSwapChain();

	DoneDescriptorSets();
	DoneDescriptorPool();
	DoneUniformBuffers();
	delete m_tempCommandBuffer;
	delete m_tempCommandPool;
	delete m_mainCommandPool;
	delete m_swapChain;
	delete m_logicalDevice;
	delete m_windowSurface;
	delete m_instance;

	assert(sm_device);
	sm_device = NULL;
}

void Device::RecreateSwapChain()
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

void Device::InitSwapChain()
{
	m_swapChain->InitDynamicResources();
	InitRenderPass();
	InitDescriptorSetLayout(); // doesn't strictly need re-creating, but is very coupled to InitGlobalPipelineLayout() anyway
	InitGlobalPipelineLayout();
	InitDepthResources();
	m_swapChain->InitFrameBuffers(m_renderPass, m_depthImageView.vkImageView);
}

void Device::DoneSwapChain()
{
	vkDeviceWaitIdle(m_logicalDevice->GetDevice());

	// SyncObjects and CommandPool can remain
	m_swapChain->DoneFrameBuffers();
	DoneDepthResources();
	DoneGlobalPipelineLayout();
	DoneDescriptorSetLayout(); // doesn't strictly need re-creating, but is very coupled to InitGlobalPipelineLayout() anyway
	DoneRenderPass();
	m_swapChain->DoneDynamicResources();
}

//
//
//

void Device::InitDepthResources()
{
    VkImageAspectFlagBits aspectFlags = (VkImageAspectFlagBits)(VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT);

	assert(m_swapChain->GetExtent().width);
	m_depthImage.InitDepthBuffer(
		m_logicalDevice,
		m_swapChain->GetExtent().width,
		m_swapChain->GetExtent().height);
	m_depthImageView.Init(
		m_logicalDevice->GetDevice(),
		m_depthImage.vkImage,
		VK_IMAGE_VIEW_TYPE_2D,
		Image::sDepthFormat,
        aspectFlags);

	// seems weird
	m_tempCommandBuffer->Begin(true);
	m_depthImage.TransitionImageLayout(m_tempCommandBuffer->Get(), Image::sDepthFormat, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, aspectFlags);
	m_tempCommandBuffer->End();

	Queue* queue = m_logicalDevice->GetQueue();
	queue->Submit(m_tempCommandBuffer->Get());
	queue->Wait();
}

void Device::DoneDepthResources()
{
	m_depthImageView.Done(m_logicalDevice->GetDevice());
	m_depthImage.Done(m_logicalDevice);
}

//
// RenderPass
//

void Device::InitRenderPass()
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
	colorAttachment.format = m_swapChain->GetFormat();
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

	VkResult result = vkCreateRenderPass(m_logicalDevice->GetDevice(), &renderPassInfo, nullptr, &m_renderPass);
	assert(result == VK_SUCCESS);
}

void Device::DoneRenderPass()
{
	vkDestroyRenderPass(m_logicalDevice->GetDevice(), m_renderPass, nullptr);
}

//
// DescriptorSetLayout: effectively part of of GraphicsPipeline, describing its descriptor inputs.
// however, it's also used as input to the DescriptorSet
//

void Device::InitDescriptorSetLayout()
{
    // DescriptorSet_Global
	{
		DescriptorSetLayout::Bindings bindings;

        bindings.AddUniformBuffers(GlobalDescriptorSetBinding_VertGlobalUniforms,   1, VK_SHADER_STAGE_VERTEX_BIT);
        bindings.AddUniformBuffers(GlobalDescriptorSetBinding_ObjectMatrixUniforms, 1, VK_SHADER_STAGE_VERTEX_BIT);

		m_descriptorSetLayout[DescriptorSet_Global].Init(m_logicalDevice->GetDevice(), bindings);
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
		    bindings.AddSamplerLayouts(MaterialDescriptorSetBinding_FragFirstMaterialSlotTexture + (int)i, 1, VK_SHADER_STAGE_FRAGMENT_BIT);
        #endif
        //bindings.AddSamplerLayouts(MaterialDescriptorSetBinding_FragDiffuse, MaxMaterialSamplers_Vert, VK_SHADER_STAGE_VERTEX_BIT); // MAT_TODO: surely this means the indices overlap?!

        bindings.AddUniformBuffers(MaterialDescriptorSetBinding_FragMaterialUniforms, 1, VK_SHADER_STAGE_FRAGMENT_BIT);

		m_descriptorSetLayout[DescriptorSet_Material].Init(m_logicalDevice->GetDevice(), bindings);
	}

    // DescriptorSet_Lighting
    {
        DescriptorSetLayout::Bindings bindings;

        bindings.AddUniformBuffers(LightingDescriptorSetBinding_LightingUniforms, 1, VK_SHADER_STAGE_FRAGMENT_BIT);

        m_descriptorSetLayout[DescriptorSet_Lighting].Init(m_logicalDevice->GetDevice(), bindings);
    }
}

void Device::DoneDescriptorSetLayout()
{
    for(size_t i = 0; i < num_DescriptorSet; ++i)
	    m_descriptorSetLayout[i].Done(m_logicalDevice->GetDevice());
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

void Device::InitUniformBuffers()
{
	size_t numSwapIndex = m_swapChain->GetNum();

    m_vertGlobalUniformChain.Init(m_logicalDevice, numSwapIndex);
    m_lightingGlobalUniformChain.Init(m_logicalDevice, numSwapIndex);
    static_assert(sizeof(PerObjectData) * MaxObjectsPerScene <= 65536, "exceeded UBO size, consider SSBO or adjust constants");
    m_objectMatrixUniforms.Init(m_logicalDevice, numSwapIndex, sizeof(PerObjectData) * MaxObjectsPerScene);
}

void Device::DoneUniformBuffers()
{
    m_vertGlobalUniformChain.Done(m_logicalDevice);
    m_lightingGlobalUniformChain.Done(m_logicalDevice);
    m_objectMatrixUniforms.Done(m_logicalDevice);
}

//
// DescriptorPool (to hold our descriptors)
// https://github.com/SaschaWillems/Vulkan/blob/master/examples/triangle/triangle.cpp suggests we can get away with a single descriptor pool
// to "tell the API the number of max. requested descriptors per type", which sounds less annoying.
//

void Device::InitDescriptorPool()
{
	size_t numSwapIndex = m_swapChain->GetNum();

    // DescriptorSet_Global
	{
		DescriptorPool::PoolSizes poolSizes(numSwapIndex);
		poolSizes.AddUniformBuffers(num_GlobalDescriptorSetBinding);

        m_descriptorPool[DescriptorSet_Global].Init(m_logicalDevice->GetDevice(), poolSizes, numSwapIndex * 1);
	}

    // DescriptorSet_Material
	{
		DescriptorPool::PoolSizes poolSizes(m_swapChain->GetNum());
		poolSizes.AddUniformBuffers(MaxMaterials * 1);                          // per material: one uniform
		poolSizes.AddSamplerLayouts(MaxMaterials * MaxMaterialSamplers_Total);  // per material: MaxMaterialSamplers_Total samplers

        m_descriptorPool[DescriptorSet_Material].Init(m_logicalDevice->GetDevice(), poolSizes, numSwapIndex * MaxMaterials);
	}

    // DescriptorSet_Lighting
    {
        DescriptorPool::PoolSizes poolSizes(numSwapIndex);
        poolSizes.AddUniformBuffers(num_LightingDescriptorSetBinding);

        m_descriptorPool[DescriptorSet_Lighting].Init(m_logicalDevice->GetDevice(), poolSizes, numSwapIndex * 1);
    }
}

void Device::DoneDescriptorPool()
{
    for (size_t i = 0; i < num_DescriptorSet; ++i)
        m_descriptorPool[i].Done(m_logicalDevice->GetDevice());
}

//
// DescriptorSets (nb. freed with descriptor pool)
// these are all the 'uniform + texture' inputs to a GraphicsPipeline
//

void Device::InitDescriptorSets()
{
	VkDevice vkLogicalDevice = m_logicalDevice->GetDevice();
	size_t numSwapImages = m_swapChain->GetNum();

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

void Device::DoneDescriptorSets()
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

void Device::InitGlobalPipelineLayout()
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
			VK_SHADER_STAGE_VERTEX_BIT,
			0,
			sizeof(PushConstants)
		}
	};
	pipelineLayoutInfo.pushConstantRangeCount = (uint32_t)ranges.size();
	pipelineLayoutInfo.pPushConstantRanges = ranges.data();

	VkResult result = vkCreatePipelineLayout(m_logicalDevice->GetDevice(), &pipelineLayoutInfo, nullptr, &m_globalPipelineLayout);
	assert(result == VK_SUCCESS);
}

void Device::DoneGlobalPipelineLayout()
{
	vkDestroyPipelineLayout(m_logicalDevice->GetDevice(), m_globalPipelineLayout, nullptr);
}

//
// CommandBuffer (these reference a VkFrameBuffer, so we need multiple ones)
//

void Device::InitCommandBuffers()
{
	m_swapChain->InitCommandBuffers(m_mainCommandPool);
}

void Device::DoneCommandBuffers()
{
	m_swapChain->DoneCommandBuffers();
}

void Device::BeginRecordCommandBuffer(CommandBuffer* commandBuffer, VkFramebuffer vkFramebuffer)
{
	commandBuffer->Begin(false);

	// start render pass
	VkRenderPassBeginInfo renderPassInfo = {};
	renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
	renderPassInfo.renderPass = m_renderPass;
	renderPassInfo.framebuffer = vkFramebuffer;

	renderPassInfo.renderArea.offset = { 0, 0 };
	renderPassInfo.renderArea.extent = m_swapChain->GetExtent();

	std::array<VkClearValue, 2> clearValues = {};
    clearValues[0].color = { s_clearColour[0], s_clearColour[1], s_clearColour[2], s_clearColour[3] };
	clearValues[1].depthStencil = { 1.0f, 0 };

	renderPassInfo.clearValueCount = (uint32_t)clearValues.size();
	renderPassInfo.pClearValues = clearValues.data(); // values for VK_ATTACHMENT_LOAD_OP_CLEAR

	commandBuffer->BeginPass(renderPassInfo);
}

void Device::EndRecordCommandBuffer(CommandBuffer* commandBuffer)
{
	commandBuffer->EndPass();

	commandBuffer->End();
}



VertexLayout* Device::CreateLayout(const VertexLayoutSetup& setup, class ShaderCode* vertexShaderCode)
{
    return new VulkanVertexLayout(setup);
}
