#include "stdafx.h"
#include "Device.h"
#include "DebugUtil/Log.h"

#include "Camera/Camera.h"
#include "Material/MaterialManager.h"
#include "Material/Material.h"
#include "Texture/TextureManager.h"
#include "Texture/TextureSetup.h"
#include "Texture/Texture.h"
#include "State/BlendState.h"
#include "DebugUtil/Locators.h"
#include "DebugUtil/Text.h"
#include "DebugUtil/Line.h"
#include "DebugUtil/Sphere.h"
#include "DebugUtil/Options/DebugOptions.h"
#include "DeviceOptions.h"
#include "Resources/Resources.h"
#include "Light/Light.h"
#include "Mesh/Mesh.h"
#include "Mesh/UnitSphere.h"
#include "Feature/FullScreenEffect.h"
#include "Feature/DeferredLighting.h"
#include "Feature/PostProcess/PostProcessStack.h"
#include "Feature/PostProcess/AntiAlias.h"
#include "Feature/PostProcess/Bloom.h"
#include "Feature/PostProcess/ChromaticShift.h"
#include "Feature/PostProcess/ToonShading.h"
#include "Feature/PostProcess/ToonOutline.h"
#include "Feature/PostProcess/ToneMap.h"
#include "Feature/PostProcess/SSAO.h"
#include "Feature/PostProcess/GodRays.h"
#include "System/FileSystem.h"

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <chrono>

#include "SDK/Vulkan/Abstractions/VulkanCommon.h"
#include "SDK/Vulkan/Abstractions/Instance.h"
#include "SDK/Vulkan/Abstractions/WindowSurface.h"
#include "SDK/Vulkan/Abstractions/PhysicalDevice.h"
#include "SDK/Vulkan/Abstractions/LogicalDevice.h"
#include "SDK/Vulkan/Abstractions/SwapChain.h"
#include "SDK/Vulkan/Abstractions/CommandPool.h"
#include "SDK/Vulkan/Abstractions/CommandBuffer.h"

#include "Buffer/VertexLayout.h"
#include "Buffer/VertexBuffer.h"
#include "Buffer/IndexBuffer.h"

#pragma comment(lib, "vulkan-1.lib")


//#define RENDER_STUB_GEOMETRY
//#define RENDER_STUB_CAMEREA

#include "Material/Material.h"
class VulkanMaterial : public Material
{
public:
	VulkanMaterial(const MaterialSetup& setup)
		: Material(setup)
	{
	}
};

struct Vertex
{
	glm::vec3 pos;
	//glm::vec3 colour;
	glm::vec2 texCoord;
};

const std::vector<Vertex> g_vertices =
{
	{ { -0.5f, -0.5f, 0.0f },/*{ 1.0f, 0.0f, 0.0f },*/{ 0.0f, 0.0f } },
	{ {  0.5f, -0.5f, 0.0f },/*{ 0.0f, 1.0f, 0.0f },*/{ 1.0f, 0.0f } },
	{ {  0.5f,  0.5f, 0.0f },/*{ 0.0f, 0.0f, 1.0f },*/{ 1.0f, 1.0f } },
	{ { -0.5f,  0.5f, 0.0f },/*{ 1.0f, 1.0f, 1.0f },*/{ 0.0f, 1.0f } },
};

const std::vector<uint16_t> g_indices =
{
	0, 1, 2, 2, 3, 0,
};

struct UniformBuffer
{
	glm::mat4 view;
	glm::mat4 proj;
};

struct PushConstants
{
	glm::mat4 model;
};

glm::mat4 m_modelMatrix; // kludge: kinda is a global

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
	m_image.InitFromFile(m_logicalDevice, m_tempCommandBuffer, "texture.jpg");
	m_imageView.Init(m_logicalDevice->GetDevice(), m_image.vkImage, VK_IMAGE_VIEW_TYPE_2D, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_ASPECT_COLOR_BIT);
	m_imageSampler.Init(m_logicalDevice->GetDevice());
	CreateVertexBuffer(g_vertices.data(), g_vertices.size(), m_vertexBuffer); // we reference m_vertexBuffer in InitCommandBuffers()
	CreateIndexBuffer(g_indices, m_indexBuffer);
	InitUniformBuffers();
	InitDescriptorPool();
	InitDescriptorSets();
	InitCommandBuffers();

	// generic stuff....
	m_materialManager = new MaterialManager(this);
	m_textureManager = new TextureManager;
	Resources::Init();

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
}

Device::~Device()
{
	vkDeviceWaitIdle(m_logicalDevice->GetDevice());

	DoneSwapChain();

	DoneDescriptorSets();
	DoneDescriptorPool();
	DoneUniformBuffers();
	m_imageSampler.Done(m_logicalDevice->GetDevice());
	m_imageView.Done(m_logicalDevice->GetDevice());
	m_image.Done(m_logicalDevice);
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

void Device::StubDrawBegin()
{
	VkResult result;

	// cpu/gpu sync
	m_swapChain->Sync();

	// get an image from the swap chain
	uint32_t imageIndex;
	result = m_swapChain->Acquire(imageIndex);

	if (result == VK_ERROR_OUT_OF_DATE_KHR)
	{
		RecreateSwapChain();
		return;
	}
	else
		assert(result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR);

	UpdateUniformBuffers(imageIndex);

	CommandBuffer* commandBuffer = m_swapChain->GetCommandBuffers()[imageIndex];
	BeginRecordCommandBuffer(
		commandBuffer,
		m_swapChain->GetFrameBuffer(imageIndex),
		m_descriptorSets[imageIndex]);

	// save for StubDrawEnd()
	m_acquiredImageIndex = imageIndex;
	m_currCommandBuffer = commandBuffer;
}

void Device::StubDrawEnd()
{
	EndRecordCommandBuffer(m_currCommandBuffer);

	VkResult result = m_swapChain->Submit(m_acquiredImageIndex, m_currCommandBuffer->Get());

	if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || m_frameBufferResized)
	{
		m_frameBufferResized = false;
		RecreateSwapChain();
	}
	else
		assert(result == VK_SUCCESS);

	m_swapChain->NextFrame();

	m_currCommandBuffer = nullptr;
}

void Device::UpdateUniformBuffers(uint32_t currentImage)
{
#ifdef RENDER_STUB_CAMEREA
	static auto startTime = std::chrono::high_resolution_clock::now();

	auto currentTime = std::chrono::high_resolution_clock::now();
	float time = std::chrono::duration<float, std::chrono::seconds::period>(currentTime - startTime).count();

	UniformBuffer ubo = {};
	m_modelMatrix = glm::rotate(glm::mat4(1.0f), time * glm::radians(90.0f), glm::vec3(0.0f, 0.0f, 1.0f));

	ubo.view = glm::lookAt(glm::vec3(0.0f, 0.0f, 2.0f), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));

	ubo.proj = glm::perspective(glm::radians(45.0f), m_swapChain->GetExtent().width / (float)m_swapChain->GetExtent().height, 0.1f, 10.0f);
	ubo.proj[1][1] *= -1; // fudge for glm using negated y axis

						  // sample code actually advocates using 'push constants' instead
	VkDevice vkLogicalDevice = m_logicalDevice->GetDevice();
	Buffer& uniformBuffer = m_uniformBuffers[currentImage];

	void* data = uniformBuffer.Map(vkLogicalDevice, 0, sizeof(ubo));
	memcpy(data, &ubo, sizeof(ubo));
	uniformBuffer.Unmap(vkLogicalDevice);
#endif
}

void Device::CreateVertexBuffer(const Vertex* pVertices, size_t numVertices, Buffer& vertexBuffer)
{
	size_t bufferSize = sizeof(Vertex) * numVertices;
	vertexBuffer.Init(m_logicalDevice, m_tempCommandBuffer, pVertices, bufferSize, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
}

void Device::CreateIndexBuffer(const std::vector<uint16_t>& indices, Buffer& indexBuffer)
{
	size_t bufferSize = sizeof(indices[0]) * indices.size();
	indexBuffer.Init(m_logicalDevice, m_tempCommandBuffer, indices.data(), bufferSize, VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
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
	InitDescriptorSetLayout(); // doesn't strictly need re-creating, but is very coupled to InitGraphicsPipeline() anyway
	InitGraphicsPipeline();
	InitDepthResources();
	m_swapChain->InitFrameBuffers(m_renderPass, m_depthImageView.vkImageView);
}

void Device::DoneSwapChain()
{
	vkDeviceWaitIdle(m_logicalDevice->GetDevice());

	// SyncObjects and CommandPool can remain
	m_swapChain->DoneFrameBuffers();
	DoneDepthResources();
	DoneGraphicsPipeline();
	DoneDescriptorSetLayout(); // doesn't strictly need re-creating, but is very coupled to InitGraphicsPipeline() anyway
	DoneRenderPass();
	m_swapChain->DoneDynamicResources();
}

//
//
//

void Device::InitDepthResources()
{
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
		VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT);

	// seems weird
	m_tempCommandBuffer->Begin(true);
	m_depthImage.TransitionImageLayout(m_tempCommandBuffer->Get(), Image::sDepthFormat, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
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
	VkResult result;

	VkDescriptorSetLayoutBinding uboLayoutBinding = {};
	uboLayoutBinding.binding = 0;
	uboLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
	uboLayoutBinding.descriptorCount = 1;
	uboLayoutBinding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT; // can be a bitmask apparently
	uboLayoutBinding.pImmutableSamplers = nullptr; // Optional TODO: revisit when we're texturing

	VkDescriptorSetLayoutBinding samplerLayoutBinding = {};
	samplerLayoutBinding.binding = 1;
	samplerLayoutBinding.descriptorCount = 1;
	samplerLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
	samplerLayoutBinding.pImmutableSamplers = nullptr;
	samplerLayoutBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT; // we'll be sampling in the *fragment* shader

	std::array<VkDescriptorSetLayoutBinding, 2> bindings = { uboLayoutBinding, samplerLayoutBinding };

	VkDescriptorSetLayoutCreateInfo layoutInfo = {};
	layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
	layoutInfo.bindingCount = static_cast<uint32_t>(bindings.size());
	layoutInfo.pBindings = bindings.data();

	result = vkCreateDescriptorSetLayout(m_logicalDevice->GetDevice(), &layoutInfo, nullptr, &m_descriptorSetLayout);
	assert(result == VK_SUCCESS);
}

void Device::DoneDescriptorSetLayout()
{
	vkDestroyDescriptorSetLayout(m_logicalDevice->GetDevice(), m_descriptorSetLayout, nullptr);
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
	VkDeviceSize bufferSize = sizeof(UniformBuffer);
	size_t numChainImages = m_swapChain->GetNum();

	m_uniformBuffers.resize(numChainImages);

	for (size_t i = 0; i < numChainImages; i++)
	{
		m_uniformBuffers[i].InitBase(
			m_logicalDevice,
			bufferSize,
			VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	}
}

void Device::DoneUniformBuffers()
{
	for (size_t i = 0; i < m_swapChain->GetNum(); i++)
		m_uniformBuffers[i].Done(m_logicalDevice);
}

//
// DescriptorPool (to hold our descriptors)
// https://github.com/SaschaWillems/Vulkan/blob/master/examples/triangle/triangle.cpp suggests we can get away with a single descriptor pool
// to "tell the API the number of max. requested descriptors per type", which sounds less annoying.
// otherwise, i can imagine we could consider the pool to effectively describe a Material where DescriptorSet is a MaterialInstance.
//

void Device::InitDescriptorPool()
{
	std::array<VkDescriptorPoolSize, 2> poolSizes = {};
	poolSizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
	poolSizes[0].descriptorCount = static_cast<uint32_t>(m_swapChain->GetNum());
	poolSizes[1].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
	poolSizes[1].descriptorCount = static_cast<uint32_t>(m_swapChain->GetNum());

	VkDescriptorPoolCreateInfo poolInfo = {};
	poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
	poolInfo.poolSizeCount = (uint32_t)poolSizes.size();
	poolInfo.pPoolSizes = poolSizes.data();
	poolInfo.maxSets = (uint32_t)m_swapChain->GetNum(); // to be able to free individual descriptor sets, set VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT in flags

	VkResult result = vkCreateDescriptorPool(m_logicalDevice->GetDevice(), &poolInfo, nullptr, &m_descriptorPool);
	assert(result == VK_SUCCESS);
}

void Device::DoneDescriptorPool()
{
	vkDestroyDescriptorPool(m_logicalDevice->GetDevice(), m_descriptorPool, nullptr);
}

//
// DescriptorSets (nb. freed with descriptor pool)
// these are all the 'uniform + texture' inputs to a GraphicsPipeline
//

void Device::InitDescriptorSets()
{
	size_t numChainImages = m_swapChain->GetNum();
	std::vector<VkDescriptorSetLayout> layouts(numChainImages, m_descriptorSetLayout); // funky, second param is thing to copy!

	VkDescriptorSetAllocateInfo allocInfo = {};
	allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
	allocInfo.descriptorPool = m_descriptorPool;
	allocInfo.descriptorSetCount = static_cast<uint32_t>(numChainImages);
	allocInfo.pSetLayouts = layouts.data();

	// allocate a descriptor set per swap chain index, directly into m_descriptorSets[]
	m_descriptorSets.resize(numChainImages);
	VkResult result = vkAllocateDescriptorSets(m_logicalDevice->GetDevice(), &allocInfo, m_descriptorSets.data());
	assert(result == VK_SUCCESS);

	// fill them
	for (size_t i = 0; i < numChainImages; i++)
	{
		VkDescriptorBufferInfo bufferInfo = {};
		bufferInfo.buffer = m_uniformBuffers[i].vkBuffer;
		bufferInfo.offset = 0;
		bufferInfo.range = sizeof(UniformBuffer);

		VkDescriptorImageInfo imageInfo = {};
		imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		imageInfo.imageView = m_imageView.vkImageView;
		imageInfo.sampler = m_imageSampler.m_vkSampler;

		std::array<VkWriteDescriptorSet, 2> descriptorWrites = {};
		// descriptorWrite.pBufferInfo = &bufferInfo;	// for descriptors that refer to buffer data
		// descriptorWrite.pImageInfo = nullptr;		// for descriptors that refer to image data
		// descriptorWrite.pTexelBufferView = nullptr;	// for descriptors that refer to buffer views

		descriptorWrites[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		descriptorWrites[0].dstSet = m_descriptorSets[i];
		descriptorWrites[0].dstBinding = 0; // binding index as it appears in the vertex shader "layout(binding = 0) uniform UniformBufferObject"
		descriptorWrites[0].dstArrayElement = 0; // it's a single element array (ie. not an array)
		descriptorWrites[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
		descriptorWrites[0].descriptorCount = 1; // can set >1
		descriptorWrites[0].pBufferInfo = &bufferInfo;

		descriptorWrites[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		descriptorWrites[1].dstSet = m_descriptorSets[i];
		descriptorWrites[1].dstBinding = 1;
		descriptorWrites[1].dstArrayElement = 0;
		descriptorWrites[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
		descriptorWrites[1].descriptorCount = 1;
		descriptorWrites[1].pImageInfo = &imageInfo;

		vkUpdateDescriptorSets(
			m_logicalDevice->GetDevice(),
			(uint32_t)descriptorWrites.size(),
			descriptorWrites.data(), // will also accept VkCopyDescriptorSet, to copy descriptors
			0,
			nullptr);
	}
}

void Device::DoneDescriptorSets()
{
}

//
// GraphicsPipeline: pretty much all state for a render (shaders, format, topology, viewport/scissor, rasterisation, blend)
// we can use dynamicState to specify what can be controlled externally
// also pushConstants: these are reset per pass and seem to be for high-frequency (eg. per model) change data
// we get a guaranteed minimum 128 bytes (so i'd thought fade, but possibly model matrix too)
//

char* LoadFile(const char* name, size_t& size)
{
	FILE* fin;
	char* buf = nullptr;

	errno_t error = fopen_s(&fin, name, "rb");
	if (!error)
	{
		fseek(fin, 0, SEEK_END);
		size = ftell(fin);
		rewind(fin);

		buf = new char[size];
		fread(buf, 1, size, fin);

		fclose(fin);
	}

	return buf;
}

VkShaderModule Device::CreateShaderModule(const char* name)
{
	size_t size;
	char* buffer = LoadFile(name, size);
	assert(buffer);

	VkShaderModuleCreateInfo createInfo = {};
	createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
	createInfo.codeSize = size;
	createInfo.pCode = reinterpret_cast<const uint32_t*>(buffer);

	VkShaderModule shaderModule;
	VkResult result = vkCreateShaderModule(m_logicalDevice->GetDevice(), &createInfo, nullptr, &shaderModule);
	assert(result == VK_SUCCESS);

	return shaderModule;
}

void Device::InitGraphicsPipeline()
{
	// vertex shader (blob)
	VkShaderModule vertShaderModule = CreateShaderModule("vert.spv");

	VkPipelineShaderStageCreateInfo vertShaderStageInfo = {};
	vertShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	vertShaderStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
	vertShaderStageInfo.module = vertShaderModule;
	vertShaderStageInfo.pName = "main";

	// fragment shader (blob)
	VkShaderModule fragShaderModule = CreateShaderModule("frag.spv");
	VkPipelineShaderStageCreateInfo fragShaderStageInfo = {};
	fragShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	fragShaderStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
	fragShaderStageInfo.module = fragShaderModule;
	fragShaderStageInfo.pName = "main";

	VkPipelineShaderStageCreateInfo shaderStages[] = { vertShaderStageInfo, fragShaderStageInfo };

	// vertex layout
	VkVertexInputBindingDescription bindingDescription = {};
	bindingDescription.binding = 0; // index into array of bindings
	bindingDescription.stride = sizeof(Vertex);
	bindingDescription.inputRate = VK_VERTEX_INPUT_RATE_VERTEX; // or VK_VERTEX_INPUT_RATE_INSTANCE

#if 1
	std::array<VkVertexInputAttributeDescription, 2> attributeDescriptions = {};
	attributeDescriptions[0].binding = 0;
	attributeDescriptions[0].location = 0;
	attributeDescriptions[0].format = VK_FORMAT_R32G32B32_SFLOAT;
	attributeDescriptions[0].offset = offsetof(Vertex, pos);

	attributeDescriptions[1].binding = 0;
	attributeDescriptions[1].location = 1;
	attributeDescriptions[1].format = VK_FORMAT_R32G32_SFLOAT;
	attributeDescriptions[1].offset = offsetof(Vertex, texCoord);
#else
	std::array<VkVertexInputAttributeDescription, 3> attributeDescriptions = {};
	attributeDescriptions[0].binding = 0;
	attributeDescriptions[0].location = 0;
	attributeDescriptions[0].format = VK_FORMAT_R32G32B32_SFLOAT;
	attributeDescriptions[0].offset = offsetof(Vertex, pos);

	attributeDescriptions[1].binding = 0;
	attributeDescriptions[1].location = 1;
	attributeDescriptions[1].format = VK_FORMAT_R32G32B32_SFLOAT;
	attributeDescriptions[1].offset = offsetof(Vertex, colour);

	attributeDescriptions[2].binding = 0;
	attributeDescriptions[2].location = 2;
	attributeDescriptions[2].format = VK_FORMAT_R32G32_SFLOAT;
	attributeDescriptions[2].offset = offsetof(Vertex, texCoord);
#endif

	// vertex input
	VkPipelineVertexInputStateCreateInfo vertexInputInfo = {};
	vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
	vertexInputInfo.vertexBindingDescriptionCount = 1;
	vertexInputInfo.pVertexBindingDescriptions = &bindingDescription;
	vertexInputInfo.vertexAttributeDescriptionCount = (uint32_t)attributeDescriptions.size();
	vertexInputInfo.pVertexAttributeDescriptions = attributeDescriptions.data();

	// input assembly
	VkPipelineInputAssemblyStateCreateInfo inputAssembly = {};
	inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
	inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST; // clearly other topologies are available
	inputAssembly.primitiveRestartEnable = VK_FALSE; // for strips, if set to VK_TRUE, then can use -1 to separate strips

													 // viewport state
	VkViewport viewport = {};
	viewport.x = 0.0f;
	viewport.y = 0.0f;
	viewport.width = (float)m_swapChain->GetExtent().width;
	viewport.height = (float)m_swapChain->GetExtent().height;
	viewport.minDepth = 0.0f;
	viewport.maxDepth = 1.0f;

	VkRect2D scissor = {}; // nb. we can override scissor (for deferred lighting), and some other pipeline properties
	scissor.offset = { 0, 0 };
	scissor.extent = m_swapChain->GetExtent();

	VkPipelineViewportStateCreateInfo viewportState = {};
	viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
	viewportState.viewportCount = 1;
	viewportState.pViewports = &viewport;
	viewportState.scissorCount = 1;
	viewportState.pScissors = &scissor;

	// rasterizer state
	VkPipelineRasterizationStateCreateInfo rasterizer = {};
	rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
	rasterizer.depthClampEnable = VK_FALSE; // set to VK_TRUE clamp, rather than clip fragments (weird. needs ? feature)
	rasterizer.rasterizerDiscardEnable = VK_FALSE; // set to VK_TRUE to skip raterisation

	rasterizer.polygonMode = VK_POLYGON_MODE_FILL; // VK_POLYGON_MODE_LINE for wireframe (needs wideLines)
	rasterizer.lineWidth = 1.0f;

	rasterizer.cullMode = VK_CULL_MODE_BACK_BIT;
	rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;

	rasterizer.depthBiasEnable = VK_FALSE;
	rasterizer.depthBiasConstantFactor = 0.0f; // Optional
	rasterizer.depthBiasClamp = 0.0f; // Optional
	rasterizer.depthBiasSlopeFactor = 0.0f; // Optional

											// MSAA
	VkPipelineMultisampleStateCreateInfo multisampling = {};
	multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
	multisampling.sampleShadingEnable = VK_FALSE;
	multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
	multisampling.minSampleShading = 1.0f; // Optional
	multisampling.pSampleMask = nullptr; // Optional
	multisampling.alphaToCoverageEnable = VK_FALSE; // Optional
	multisampling.alphaToOneEnable = VK_FALSE; // Optional

											   // TODO: VkPipelineDepthStencilStateCreateInfo

											   // Colour blend
	VkPipelineColorBlendAttachmentState colorBlendAttachment = {};
	colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
	colorBlendAttachment.blendEnable = VK_FALSE;
	colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_ONE; // Optional
	colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ZERO; // Optional
	colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD; // Optional
	colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; // Optional
	colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO; // Optional
	colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD; // Optional

	VkPipelineColorBlendStateCreateInfo colorBlending = {};
	colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
	colorBlending.logicOpEnable = VK_FALSE;
	colorBlending.logicOp = VK_LOGIC_OP_COPY; // Optional
	colorBlending.attachmentCount = 1;
	colorBlending.pAttachments = &colorBlendAttachment;
	colorBlending.blendConstants[0] = 0.0f; // Optional
	colorBlending.blendConstants[1] = 0.0f; // Optional
	colorBlending.blendConstants[2] = 0.0f; // Optional
	colorBlending.blendConstants[3] = 0.0f; // Optional

											// Dynamic state
											// TODO: these are the values straight from the sample code, we'd want scissor in here too
	VkDynamicState dynamicStates[] =
	{
		VK_DYNAMIC_STATE_VIEWPORT,
		VK_DYNAMIC_STATE_LINE_WIDTH
	};

	VkPipelineDynamicStateCreateInfo dynamicState = {};
	dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
	dynamicState.dynamicStateCount = 2;
	dynamicState.pDynamicStates = dynamicStates;

	//
	VkPipelineDepthStencilStateCreateInfo depthStencil = {};
	depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
	depthStencil.depthTestEnable = VK_TRUE;
	depthStencil.depthWriteEnable = VK_TRUE;
	depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;

	depthStencil.depthBoundsTestEnable = VK_FALSE;
	depthStencil.minDepthBounds = 0.0f; // Optional
	depthStencil.maxDepthBounds = 1.0f; // Optional

	depthStencil.stencilTestEnable = VK_FALSE;
	depthStencil.front = {}; // Optional
	depthStencil.back = {}; // Optional

							// TODO: this isn't using any of the above, so clearly is incomlete at this point
	VkPipelineLayoutCreateInfo pipelineLayoutInfo = {};
	pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	pipelineLayoutInfo.setLayoutCount = 1;
	pipelineLayoutInfo.pSetLayouts = &m_descriptorSetLayout;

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

	VkResult result = vkCreatePipelineLayout(m_logicalDevice->GetDevice(), &pipelineLayoutInfo, nullptr, &m_pipelineLayout);
	assert(result == VK_SUCCESS);

	//
	VkGraphicsPipelineCreateInfo pipelineInfo = {};
	pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
	pipelineInfo.stageCount = 2;
	pipelineInfo.pStages = shaderStages;
	pipelineInfo.pVertexInputState = &vertexInputInfo;
	pipelineInfo.pInputAssemblyState = &inputAssembly;
	pipelineInfo.pViewportState = &viewportState;
	pipelineInfo.pRasterizationState = &rasterizer;
	pipelineInfo.pMultisampleState = &multisampling;
	pipelineInfo.pDepthStencilState = &depthStencil;
	pipelineInfo.pColorBlendState = &colorBlending;
	pipelineInfo.pDynamicState = nullptr; // Optional

	pipelineInfo.layout = m_pipelineLayout; // reference our layout

	pipelineInfo.renderPass = m_renderPass; // reference our pass
	pipelineInfo.subpass = 0; // sub-pass this will be used in

	pipelineInfo.basePipelineHandle = VK_NULL_HANDLE; // Optional (used for deriving new pipelines from existing ones)
	pipelineInfo.basePipelineIndex = -1; // Optional (alternate mechanism, by index)

	result = vkCreateGraphicsPipelines(m_logicalDevice->GetDevice(), VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &m_graphicsPipeline); // second param is pipeline cache
	assert(result == VK_SUCCESS);

	// cleanup
	vkDestroyShaderModule(m_logicalDevice->GetDevice(), fragShaderModule, nullptr);
	vkDestroyShaderModule(m_logicalDevice->GetDevice(), vertShaderModule, nullptr);
}

void Device::DoneGraphicsPipeline()
{
	vkDestroyPipeline(m_logicalDevice->GetDevice(), m_graphicsPipeline, nullptr);
	vkDestroyPipelineLayout(m_logicalDevice->GetDevice(), m_pipelineLayout, nullptr);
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

void Device::BeginRecordCommandBuffer(CommandBuffer* commandBuffer, VkFramebuffer vkFramebuffer, VkDescriptorSet vkDescriptorSet)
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
	clearValues[0].color = { 0.0f, 0.0f, 0.0f, 1.0f };
	clearValues[1].depthStencil = { 1.0f, 0 };

	renderPassInfo.clearValueCount = (uint32_t)clearValues.size();
	renderPassInfo.pClearValues = clearValues.data(); // values for VK_ATTACHMENT_LOAD_OP_CLEAR

	commandBuffer->BeginPass(renderPassInfo);

	QueuePassCommands(commandBuffer, vkDescriptorSet);
}

void Device::EndRecordCommandBuffer(CommandBuffer* commandBuffer)
{
	commandBuffer->EndPass();

	commandBuffer->End();
}

void Device::QueuePassCommands(CommandBuffer* commandBuffer, VkDescriptorSet vkDescriptorSet)
{
	PushConstants pushConstants;
	pushConstants.model = m_modelMatrix;
	commandBuffer->PushConstants(m_pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, &pushConstants, sizeof(pushConstants));

	commandBuffer->BindPipeline(m_graphicsPipeline);
	commandBuffer->BindVertexBuffer(m_graphicsPipeline, m_vertexBuffer.vkBuffer);
	commandBuffer->BindIndexBuffer(m_indexBuffer.vkBuffer, VK_INDEX_TYPE_UINT16);
	commandBuffer->BindDescriptorSets(
		m_pipelineLayout, // descriptor sets can be used with any pipeline
		0, // first set index
		1, // number of sets
		&vkDescriptorSet);

#ifdef RENDER_STUB_GEOMETRY
	//commandBuffer->Draw(3);
	commandBuffer->DrawIndexed(g_indices.size());

	pushConstants.model[3][0] -= 0.5f; // x offset to left
	pushConstants.model[3][2] += 0.5f; // a little closer
	commandBuffer->PushConstants(m_pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, &pushConstants, sizeof(pushConstants));
	commandBuffer->DrawIndexed(g_indices.size());
#endif
}













// Tonemap's DYNAMIC_EXPOSURE doesn't work well in the viewer scene
void Device::HACK_SetToneMapLumContrib(float value)
{
	//m_toneMap->SetLumContrib(value);
}

void Device::HACK_EnableGodRays(bool value)
{
	//m_effectStack->SetPostProcessEnabled(m_godRays, value);
}

void Device::SetRenderTargets(Texture** renderTargets, unsigned int numRenderTargets, Texture* depthStencil, const bool readOnlyDepthStencil)
{
/*
	ID3D11RenderTargetView* rtView[MaxRenderTargets] = { 0 };
	assert(numRenderTargets <= MaxRenderTargets);

	for (unsigned int i = 0; i < numRenderTargets; ++i)
	{
		Texture* renderTarget = renderTargets[i];

		if (renderTarget)
		{
			assert(renderTarget->GetType() == Texture::RenderTarget);
			DX11RenderTargetTexture* deviceTarget = (DX11RenderTargetTexture*)renderTarget;

			assert(deviceTarget);
			rtView[i] = deviceTarget->m_renderTargetView;
		}
	}

	ID3D11DepthStencilView* dsView = NULL;
	if (depthStencil)
	{
		DX11DepthStencilTexture* deviceDepthStencil = (DX11DepthStencilTexture*)depthStencil;

		assert(depthStencil->GetType() == Texture::DepthBuffer);
		dsView = readOnlyDepthStencil ? deviceDepthStencil->m_depthStencilViewReadOnly : deviceDepthStencil->m_depthStencilView;
	}

	InternalSetRenderTargets(MaxRenderTargets, &rtView[0], dsView);
*/
}

void Device::CreateNullCamera()
{
/*
	Camera::PerspectiveVars nullPerspectiveVars;
	nullPerspectiveVars.m_aspect = GetAspect();
	m_nullCamera = new Camera;
	m_nullCamera->SetPerspectiveVars(nullPerspectiveVars);
*/
}

void Device::CreateFullScreenShaders()
{
	/*memset(m_fullScreenShader, 0, sizeof(m_fullScreenShader));

	std::vector<std::string> defines;
	m_fullScreenShader[FullScreenShader_Copy] = new FullScreenEffect(this, "CopyVertex.hlsl", "CopyPixel.hlsl", defines);

	defines.push_back("COPY_RRR");
	m_fullScreenShader[FullScreenShader_CopyRRR] = new FullScreenEffect(this, "CopyVertex.hlsl", "CopyPixel.hlsl", defines);

	defines.clear();
	m_fullScreenShader[FullScreenShader_LineariseDepth] = new FullScreenEffect(this, "CopyVertex.hlsl", "LineariseDepthPixel.hlsl", defines);*/
}

void Device::DestroyFullScreenShaders()
{
	/*for (unsigned int i = 0; i < num_FullScreenShader; ++i)
	{
		delete m_fullScreenShader[i];
	}*/
}

void Device::RenderFullScreenShader(FullScreenShader fullScreenShader)
{
	/*m_fullScreenShader[fullScreenShader]->Render(this);*/
}

Texture* Device::CreateTexture(const TextureSetup& setup, int* loadResult)
{
	/*if (loadResult)
		*loadResult = 0;

	if (setup.m_filenames.size() > 1)
	{
		size_t numFaces = setup.m_filenames.size();
		LoadTextureResult* result = new LoadTextureResult[numFaces];

		D3D11_TEXTURE2D_DESC firstFaceDesc;
		bool is_x2bias;

		for (unsigned int i = 0; i < numFaces; ++i)
		{
			const std::string& sideName = setup.m_filenames[i];

			std::wstring wName;
			wName.assign(sideName.begin(), sideName.end());

			result[i] = LoadTexture(wName.c_str(), setup.m_forceLinear, setup.m_forceWICLoader, setup.m_stripPath);
			assert(result[i].view);

			if (loadResult)
				*loadResult |= result[i].resultFlags;

			bool side_is_x2bias = (result[i].resultFlags & LoadResult_IsX2Bias);

			if (i == 0)
			{
				PopulateDesc(result[i].resource, firstFaceDesc);
				is_x2bias = side_is_x2bias;
			}
			else
			{
				D3D11_TEXTURE2D_DESC desc;
				PopulateDesc(result[i].resource, desc);
				assert(desc.Width == firstFaceDesc.Width);
				assert(desc.Height == firstFaceDesc.Height);
				assert(side_is_x2bias == is_x2bias);
			}
		}

		D3D11_TEXTURE2D_DESC desc;
		desc.Width = firstFaceDesc.Width;
		desc.Height = firstFaceDesc.Height;
		desc.MipLevels = firstFaceDesc.MipLevels;
		desc.ArraySize = (UINT)numFaces;
		desc.Format = firstFaceDesc.Format;
		desc.SampleDesc.Count = 1;
		desc.SampleDesc.Quality = 0;
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		desc.CPUAccessFlags = 0;
		desc.MiscFlags = setup.m_isCubeMap ? D3D11_RESOURCE_MISC_TEXTURECUBE : 0;

		ID3D11Texture2D* dxDstTexture;
		HRESULT hr = m_device->CreateTexture2D(&desc, NULL, &dxDstTexture);
		assert(SUCCEEDED(hr));

		SetDebugObjectName(dxDstTexture, setup.m_name);

		for (UINT face = 0; face < numFaces; ++face)
		{
			for (UINT mip = 0; mip < desc.MipLevels; ++mip)
			{
				UINT dstIndex = face * desc.MipLevels + mip;

				m_immediateContext->CopySubresourceRegion(
					dxDstTexture,
					dstIndex,
					0, 0, 0,
					result[face].resource,
					mip,
					NULL);
			}

			result[face].resource->Release();
			result[face].view->Release();
		}

		D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc;
		viewDesc.Format = desc.Format;
		if (setup.m_isCubeMap)
		{
			viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE;
			viewDesc.TextureCube.MipLevels = desc.MipLevels;
			viewDesc.TextureCube.MostDetailedMip = 0;
		}
		else
		{
			viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;

			viewDesc.Texture2DArray.MostDetailedMip = 0;
			viewDesc.Texture2DArray.MipLevels = desc.MipLevels;

			viewDesc.Texture2DArray.FirstArraySlice = 0;
			viewDesc.Texture2DArray.ArraySize = (UINT)numFaces;
		}

		ID3D11ShaderResourceView* dxView = NULL;
		hr = m_device->CreateShaderResourceView(dxDstTexture, &viewDesc, &dxView);
		assert(SUCCEEDED(hr));

		DX11Texture* deviceTexture = DX11Texture::Create(m_device, setup.m_name, dxDstTexture, dxView, desc.Width, desc.Height, Texture::CubeMap);

		delete[] result;

		return deviceTexture;
	}
	else
	{
		std::string filename = setup.m_filenames[0];

		std::wstring wName;
		wName.assign(filename.begin(), filename.end()); // thanks http://blog.mijalko.com/2008/06/convert-stdstring-to-stdwstring.html

		for (std::wstring::iterator iter = wName.begin(); iter != wName.end(); ++iter)
			if (*iter == '\\')
				*iter = '/';

		LoadTextureResult result = LoadTexture(wName.c_str(), setup.m_forceLinear, setup.m_forceWICLoader, setup.m_stripPath);

		if (loadResult)
			*loadResult |= result.resultFlags;

		if (result.view)
		{
			D3D11_TEXTURE2D_DESC desc;
			PopulateDesc(result.resource, desc);
			return DX11Texture::Create(m_device, filename, result.resource, result.view, desc.Width, desc.Height, Texture::Texture2D);
		}

		return NULL;
	}*/return NULL;
}

Texture* Device::CreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, RenderTargetFormat format)
{
	/*DXGI_FORMAT dxFormat;
	bool applySRGB = true;

	switch (format)
	{
	case RenderTargetFormat_BackBufferCompatible:
	{
		D3D11_RENDER_TARGET_VIEW_DESC desc;
		m_backBuffer->m_renderTargetView->GetDesc(&desc);

		dxFormat = desc.Format;
	}
	break;

	case RenderTargetFormat_ARGB_Float:
#ifdef DEVICE_USE_32BIT_FLOAT_TARGETS
		dxFormat = DXGI_FORMAT_R32G32B32A32_FLOAT;
#else
		dxFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;
#endif
		break;

	case RenderTargetFormat_ARGB_U8:
	case RenderTargetFormat_ARGB_U8_Linear:
		dxFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
		applySRGB = (format != RenderTargetFormat_ARGB_U8_Linear);
		break;

	case RenderTargetFormat_R_Float:
#ifdef DEVICE_USE_32BIT_FLOAT_TARGETS
		dxFormat = DXGI_FORMAT_R32_FLOAT;
#else
		dxFormat = DXGI_FORMAT_R16_FLOAT;
#endif
		break;

	case RenderTargetFormat_R_U8_Linear:
		dxFormat = DXGI_FORMAT_R8_UNORM;
		applySRGB = false; // there is no non-linear (SRGB) version
		break;

	default:
		assert(0);
		break;
	}

	if (applySRGB)
		dxFormat = SRGBiseFormat(dxFormat);

	return InternalCreateRenderTarget(debugName, width, height, dxFormat);*/return NULL;
}

Texture* Device::CreateDepthBuffer(const ResourceName& debugName, const unsigned int width, const unsigned int height)
{
	/*
	// Texture (nb. compatible formats cribbed from http://www.gamedev.net/topic/604931-directx-11-depth-stencil/)
	D3D11_TEXTURE2D_DESC desc;
	desc.Width = width;
	desc.Height = height;
	desc.MipLevels = 1;
	desc.ArraySize = 1;
	desc.Format = DXGI_FORMAT_R24G8_TYPELESS;
	desc.SampleDesc.Count = 1;
	desc.SampleDesc.Quality = 0;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
	desc.CPUAccessFlags = 0;
	desc.MiscFlags = 0;

	ID3D11Texture2D* dxDstTexture;
	HRESULT hr = m_device->CreateTexture2D(&desc, NULL, &dxDstTexture);
	assert(SUCCEEDED(hr));

#ifdef DEBUG_USE_OBJECT_NAMES
	SetDebugObjectName(dxDstTexture, debugName.m_text);
#endif

	// SRV
	D3D11_SHADER_RESOURCE_VIEW_DESC srViewDesc;
	srViewDesc.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
	srViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srViewDesc.TextureCube.MipLevels = desc.MipLevels;
	srViewDesc.TextureCube.MostDetailedMip = 0;

	ID3D11ShaderResourceView* dxShaderResourceView = NULL;
	hr = m_device->CreateShaderResourceView(dxDstTexture, &srViewDesc, &dxShaderResourceView);
	assert(SUCCEEDED(hr));

	// DSV
	D3D11_DEPTH_STENCIL_VIEW_DESC dsViewDesc;
	dsViewDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	dsViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	dsViewDesc.Texture2D.MipSlice = 0;
	dsViewDesc.Flags = 0;

	ID3D11DepthStencilView* dxDepthStencilView = NULL;
	hr = m_device->CreateDepthStencilView(dxDstTexture, &dsViewDesc, &dxDepthStencilView);
	assert(SUCCEEDED(hr));

	// read only DSV (thanks MJP: https://www.gamedev.net/topic/589695-directx11-and-deferred-rendering/page-2#entry4747808)
	dsViewDesc.Flags = D3D11_DSV_READ_ONLY_DEPTH | D3D11_DSV_READ_ONLY_DEPTH;
	ID3D11DepthStencilView* dxDepthStencilViewReadOnly = NULL;
	hr = m_device->CreateDepthStencilView(dxDstTexture, &dsViewDesc, &dxDepthStencilViewReadOnly);
	assert(SUCCEEDED(hr));

	//
	DX11DepthStencilTexture* deviceTexture = DX11DepthStencilTexture::Create(
		m_device, "DepthStencil",
		dxDstTexture,
		dxShaderResourceView,
		dxDepthStencilView, dxDepthStencilViewReadOnly,
		desc.Width, desc.Height,
		Texture::DepthBuffer);
	return deviceTexture;*/return NULL;
}

Material* Device::CreateMaterial(const MaterialSetup& setup)
{
	/*return new DX11Material(setup);*/return new VulkanMaterial(setup);
}

TextureSampler* Device::CreateTextureSampler(const class TextureSamplerSetup& samplerSetup)
{
	return /*DX11TextureSampler::Create(m_device, samplerSetup);*/NULL;
}

BlendState* Device::CreateBlendState(const ResourceName& debugName, const BlendStateSetup& setup)
{
	return /*DX11BlendState::Create(m_device, debugName, setup);*/NULL;
}

RasteriserState* Device::CreateRasteriserState(const ResourceName& debugName, const RasteriserStateSetup& setup)
{
	return /*DX11RasteriserState::Create(m_device, debugName, setup);*/NULL;
}

DepthStencilState* Device::CreateDepthStencilState(const ResourceName& debugName, const DepthStencilStateSetup& setup)
{
	return /*DX11DepthStencilState::Create(m_device, debugName, setup);*/NULL;
}

class VulkanVertexLayout : public VertexLayout
{
public:
	VulkanVertexLayout()
		: VertexLayout(sizeof(Vertex))
	{
	}
};

VertexLayout* Device::CreateLayout(const VertexLayoutSetup& setup, class ShaderCode* vertexShaderCode)
{
	return /*DX11VertexLayout::Create(m_device, setup, vertexShaderCode);*/new VulkanVertexLayout();
}

class VulkanGenericBuffer
{
public:
	VulkanGenericBuffer(LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, const VkBufferUsageFlagBits usage)
	{
		size_t bufferSize = structSize * num;
		m_buffer.Init(logicalDevice, tempCommandBuffer, data, bufferSize, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
	}
	~VulkanGenericBuffer()
	{
		m_buffer.Done(Device::sm_device->m_logicalDevice);
	}

	Buffer m_buffer;
};

class VulkanVertexBuffer : public VertexBuffer, public VulkanGenericBuffer
{
public:
	VulkanVertexBuffer(LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const ResourceName& debugName, const void* data, const UINT structSize, const UINT num)
		: VulkanGenericBuffer(logicalDevice, tempCommandBuffer, debugName, data, structSize, num, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)
	{
	}
};

class VulkanIndexBuffer : public IndexBuffer, public VulkanGenericBuffer
{
public:
	VulkanIndexBuffer(LogicalDevice* logicalDevice, CommandBuffer* tempCommandBuffer, const ResourceName& debugName, const void* data, const UINT structSize, const UINT num)
		: VulkanGenericBuffer(logicalDevice, tempCommandBuffer, debugName, data, structSize, num, VK_BUFFER_USAGE_INDEX_BUFFER_BIT)
	{
	}
};

VertexBuffer* Device::CreateVertexBuffer(const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, class VertexLayout* layout, const bool isDynamic)
{
	//return /*DX11VertexBuffer::Create(m_device, debugName, data, num, layout, isDynamic);*/NULL;
	return new VulkanVertexBuffer(
		m_logicalDevice,
		m_tempCommandBuffer,
		debugName,
		data,
		structSize,
		num);
}

IndexBuffer* Device::CreateIndexBuffer(const ResourceName& debugName, const void* data, const UINT num)
{
	//return /*DX11IndexBuffer::Create(m_device, debugName, data, num);*/NULL;
	return new VulkanIndexBuffer(
		m_logicalDevice,
		m_tempCommandBuffer,
		debugName,
		data,
		(UINT)sizeof(UINT32),
		num);
}

ConstantBuffer* Device::CreateConstantBuffer(const ResourceName& debugName, const void* data, const UINT num, const bool isDynamic)
{
	return /*DX11ConstantBuffer::Create(m_device, debugName, data, num, isDynamic);*/NULL;
}

ShaderCode* Device::Compile(const ShaderCodeSetup& setup, LightingConfig* overrideLightingConfig, bool assertOnError)
{
	/*
		LightingConfig& lightingConfig = overrideLightingConfig ? *overrideLightingConfig : m_lightingConfig;
		ShaderDefineVector engineDefines;

		if (setup.HasDefine("LIGHTING"))
		{
			// apply engine-wide defines
	#ifdef DEFERRED_LIGHTING
			if (setup.HasDefine("PREVENT_DEFERRED_LIGHTING"))
				; // workaround for ResourceParams::LoadFlags_ForceTransparent
			else
				AddShaderDefineToVector(engineDefines, "DEFERRED_LIGHTING", "1");
	#endif

	#ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
			AddShaderDefineToVector(engineDefines, "DEFERRED_LIGHTING_DEBUG_POS_BUFFER", "1");
	#endif

	#ifdef DEFERRED_LIGHTING_FLOAT_NORMALS
			AddShaderDefineToVector(engineDefines, "DEFERRED_LIGHTING_FLOAT_NORMALS", "1");
	#endif

			for (unsigned int i = 0, mask = 1; i < lightingConfig.m_numLights; ++i, mask <<= 1)
			{
				std::string define;
				define.append("APPLY_LIGHT_");

				if (lightingConfig.m_lightFlagsPoint & mask)
					define.append("POS_");
				else
					define.append("DIR_");

				char index[2];
				index[0] = '0' + i;
				index[1] = 0;
				assert(index[0] <= '9');
				define.append(index);

				AddShaderDefineToVector(engineDefines, define, "1");
			}
		}
		// else we'll assume it's something to be done after lighting (eg. debug rendering)

		return DX11ShaderCode::Create(m_device, setup, engineDefines, assertOnError);*/return NULL;
}

VertexShader* Device::CreateVertexShader(ShaderCode* shaderCode, bool assertOnError)
{
	/*return DX11VertexShader::Create(m_device, shaderCode, assertOnError);*/return NULL;
}

PixelShader* Device::CreatePixelShader(ShaderCode* shaderCode, bool assertOnError)
{
	/*return DX11PixelShader::Create(m_device, shaderCode, assertOnError);*/return NULL;
}

void Device::RecompileShaders(VertexShader** vertexShaderRef, PixelShader** pixelShaderRef, LightingConfig* overrideLightingConfig)
{
/*#ifdef DEBUG_ALLOW_SHADER_REBUILD
	DX11VertexShader* deviceVertexShader = (DX11VertexShader*)*vertexShaderRef;
	DX11PixelShader* devicePixelShader = (DX11PixelShader*)*pixelShaderRef;

	VertexShader* vertexShader = NULL;
	PixelShader* pixelShader = NULL;

	std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(Compile(deviceVertexShader->m_shaderCodeSetup, overrideLightingConfig, false));
	if (vertexShaderCode.get())
		vertexShader = CreateVertexShader(vertexShaderCode.get(), false);

	std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(Compile(devicePixelShader->m_shaderCodeSetup, overrideLightingConfig, false));
	if (pixelShaderCode.get())
		pixelShader = CreatePixelShader(pixelShaderCode.get(), false);

	if (vertexShaderCode && pixelShaderCode)
	{
		delete *vertexShaderRef;
		delete *pixelShaderRef;

		*vertexShaderRef = vertexShader;
		*pixelShaderRef = pixelShader;
	}
	else
	{
		delete vertexShader;
		delete pixelShader;
	}
#endif*/
}

void* Device::Map(VertexBuffer* vertexBuffer)
{
	/*DX11VertexBuffer* deviceBuffer = (DX11VertexBuffer*)vertexBuffer;
	return MapGenericBuffer(deviceBuffer);*/return NULL;
}

void Device::Unmap(VertexBuffer* vertexBuffer)
{
	/*DX11VertexBuffer* deviceBuffer = (DX11VertexBuffer*)vertexBuffer;
	UnmapGenericBuffer(deviceBuffer);*/
}

void* Device::Map(ConstantBuffer* constantBuffer)
{
	/*DX11ConstantBuffer* deviceBuffer = (DX11ConstantBuffer*)constantBuffer;
	return MapGenericBuffer(deviceBuffer);*/return NULL;
}

void Device::Unmap(ConstantBuffer* constantBuffer)
{
	/*DX11ConstantBuffer* deviceBuffer = (DX11ConstantBuffer*)constantBuffer;
	UnmapGenericBuffer(deviceBuffer);*/
}

// note: this doesn't do CopyTexture(), probably it should
Texture* Device::CreateStagingTextureToRead(Texture* srcTexture)
{
	/*HRESULT hres;

	DX11Texture* deviceSrcTexture = (DX11Texture*)srcTexture;
	ID3D11Resource* dxSrcResource = deviceSrcTexture->m_resource;

	ID3D11Texture2D* dxSrcTexture2D = NULL;
	hres = dxSrcResource->QueryInterface(__uuidof(ID3D11Texture2D), (LPVOID*)&dxSrcTexture2D);
	assert(SUCCEEDED(hres));

	D3D11_TEXTURE2D_DESC desc = { 0 };
	dxSrcTexture2D->GetDesc(&desc);

	desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	desc.Usage = D3D11_USAGE_STAGING;
	desc.BindFlags = 0;

	ID3D11Texture2D* dxDstTexture2D = NULL;
	hres = m_device->CreateTexture2D(&desc, NULL, &dxDstTexture2D);
	assert(SUCCEEDED(hres));

	std::string name = srcTexture->GetName();
	name.append("-staging");

	Texture* dstTexture = DX11Texture::Create(m_device, name, dxDstTexture2D, NULL, desc.Width, desc.Height, DX11Texture::Type_Readable);

	dxSrcTexture2D->Release();

	return dstTexture;*/return NULL;
}

void* Device::Map(Texture* texture, UINT lod, bool read, bool write, UINT* rowPitch, UINT* depthPitch)
{
	/*assert(!read || texture->GetType() == DX11Texture::Type_Readable); // can only read from textures created from CreateStagingTextureToRead()

	DX11Texture* nativeTexture = (DX11Texture*)texture;
	ID3D11Resource* resource = nativeTexture->m_resource;

	return InternalMap(resource, lod, read, write, rowPitch, depthPitch);*/return NULL;
}

void Device::Unmap(Texture* texture, UINT lod)
{
	/*DX11Texture* nativeTexture = (DX11Texture*)texture;
	ID3D11Resource* resource = nativeTexture->m_resource;

	m_immediateContext->Unmap(resource, lod);*/
}

void Device::AddPostProcess(PostProcess* postProcess, const int postProcessFlags, const int forcedIndex)
{
	/*m_effectStack->AddPostProcess(this, postProcess, postProcessFlags, forcedIndex);*/
}

void Device::RemovePostProcess(PostProcess* postProcess)
{
	/*m_effectStack->RemovePostProcess(this, postProcess);*/
}

Texture* Device::GetDepthStencilTexture() const
{
	/*return m_frameViewVars->m_depthStencilTexture;*/return NULL;
}

Texture* Device::GetDeferredNormalsTexture() const
{
	/*return m_frameViewVars->m_deferredLighting->GetNormal();*/return NULL;
}

Texture* Device::GetTransparentPassTarget()
{
	/*return m_effectStack->GetHead(this);*/return NULL;
}

DirectX::XMMATRIX Device::BuildWorldViewProjectionMatrix(const DirectX::XMMATRIX& worldMatrix, Camera* camera)
{
	PerObjectVertexConstantBuffer cb;

	BuildPerObjectVertexConstantBuffer(&cb, worldMatrix, camera);

	return cb.m_worldViewProjection;
}

void Device::BeginFrame()
{
	StubDrawBegin();
}

void Device::BeginView(ViewVars* customViewVars)
{
	m_frameViewVars = customViewVars ? customViewVars : &m_defaultViewVars;

/*
	// cheeky fixup as data is non-const (we could copy data instead)
	if (customViewVars)
	{
		if (customViewVars->m_depthStencilTexture == NULL)
			customViewVars->m_depthStencilTexture = m_defaultViewVars.m_depthStencilTexture;
		if (customViewVars->m_deferredLighting == NULL)
			customViewVars->m_deferredLighting = m_defaultViewVars.m_deferredLighting;
	}
	else
	{
		m_defaultViewVars.m_renderTargetTexture = m_effectStack->GetHead(this);
	}

#ifdef DEFERRED_LIGHTING
	m_frameViewVars->m_deferredLighting->SetupMainPass(m_frameViewVars->m_depthStencilTexture);
#else
	// set the render target as the back buffer
	assert(m_depthStencilTexture);

	Texture* head = m_effectStack->GetHead(this);
	Texture* mrt[] = { head };
	SetRenderTargets(mrt, ARRAY_SIZE(mrt), m_depthStencilTexture);

	ClearRenderTarget(head, NULL);
#endif

	ClearCurrentDepthStencil();

	Line::BeginFrame();
	Locators::BeginFrame();
	Text::BeginFrame();
	Sphere::BeginFrame();*/
}

void Device::SetCamera(Camera* camera)
{
	m_activeCamera = camera;

	Text::SetViewMatrix(camera->GetViewMatrix(), camera->GetPerspectiveMatrix());

	// vulkan extras: set view and proj in uniform buffer
	UniformBuffer ubo = {};
	memcpy(&ubo.view, &camera->GetViewMatrix(), sizeof(ubo.view));
	memcpy(&ubo.proj, &camera->GetPerspectiveMatrix(), sizeof(ubo.proj));
	ubo.proj[1][1] *= -1; // fudge for glm using negated y axis

	VkDevice vkLogicalDevice = m_logicalDevice->GetDevice();
	Buffer& uniformBuffer = m_uniformBuffers[m_acquiredImageIndex];
	void* data = uniformBuffer.Map(vkLogicalDevice, 0, sizeof(ubo));
	memcpy(data, &ubo, sizeof(ubo));
	uniformBuffer.Unmap(vkLogicalDevice);
}


void Device::EndView()
{

}

void Device::ClearRenderTarget(Texture* texture, float* clearColour4)
{
#if 0
	assert(texture->GetType() == Texture::RenderTarget);

	if (clearColour4 == NULL)
		clearColour4 = g_clearColour;

	DX11RenderTargetTexture* dxTexture = (DX11RenderTargetTexture*)texture;

#ifdef USE_SRGB
	float srgbClearColour4[4];
	bool srgbise = dxTexture->m_format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;

#ifdef DEFERRED_LIGHTING
	Texture* effectHeadTexture = m_effectStack->GetHead(this);
	DX11RenderTargetTexture* deviceHeadTexture = (DX11RenderTargetTexture*)effectHeadTexture;

	if (texture->GetName() == "DeferredDiffuse" /*&& deviceHeadTexture->m_format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB*/)
		srgbise = true; // we'll CopyTexture from it, so the clear colour needs fixing
#endif

	if (srgbise)
	{
		srgbClearColour4[0] = SRGBiseChannel(clearColour4[0]);
		srgbClearColour4[1] = SRGBiseChannel(clearColour4[1]);
		srgbClearColour4[2] = SRGBiseChannel(clearColour4[2]);
		srgbClearColour4[3] = clearColour4[3];
		clearColour4 = srgbClearColour4;
	}
#endif

	m_immediateContext->ClearRenderTargetView(dxTexture->m_renderTargetView, clearColour4);
#endif
}

void Device::ClearCurrentDepthStencil()
{
	//m_immediateContext->ClearDepthStencilView(m_currentRenderTargets.m_depthStencilView, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
}

void Device::SetVertexShader(VertexShader* shader)
{
	/*DX11VertexShader* deviceVertexShader = (DX11VertexShader*)shader;
	m_immediateContext->VSSetShader(deviceVertexShader->m_vertexShader, NULL, 0);*/
}

void Device::SetPixelShader(PixelShader* shader)
{
	/*DX11PixelShader* devicePixelShader = (DX11PixelShader*)shader;
	m_immediateContext->PSSetShader(devicePixelShader->m_pixelShader, NULL, 0);*/
}

void Device::SetVertexBuffer(VertexBuffer* vertexBuffer)
{
	/*DX11VertexBuffer* deviceVertexBuffer = (DX11VertexBuffer*)vertexBuffer;

	// https://msdn.microsoft.com/en-us/library/windows/desktop/bb205117(v=vs.85).aspx#Create_Input_Buffers
	UINT stride = deviceVertexBuffer->m_stride;
	UINT offset = 0;

	ID3D11Buffer* dxBuffer = deviceVertexBuffer->m_d3dBuffer;
	m_immediateContext->IASetVertexBuffers(
		0,              // the first input slot for binding
		1,              // the number of buffers in the array
		&dxBuffer,      // the array of vertex buffers
		&stride,        // array of stride values, one for each buffer
		&offset);       // array of offset values, one for each buffer

						// Set the input layout
	m_immediateContext->IASetInputLayout(deviceVertexBuffer->m_vertexLayout);*/

	VulkanVertexBuffer* deviceVertexBuffer = (VulkanVertexBuffer*)vertexBuffer;
	m_currCommandBuffer->BindVertexBuffer(m_graphicsPipeline, deviceVertexBuffer->m_buffer.vkBuffer);
}

void Device::SetIndexBuffer(IndexBuffer* indexBuffer)
{
	/*DX11IndexBuffer* deviceIndexBuffer = (DX11IndexBuffer*)indexBuffer;

	m_immediateContext->IASetIndexBuffer(deviceIndexBuffer->m_d3dBuffer, DXGI_FORMAT_R32_UINT, 0);*/

	VulkanIndexBuffer* deviceIndexBuffer = (VulkanIndexBuffer*)indexBuffer;
	m_currCommandBuffer->BindIndexBuffer(deviceIndexBuffer->m_buffer.vkBuffer, VK_INDEX_TYPE_UINT32);
}

void Device::SetVertexConstantBuffer(const UINT slot, ConstantBuffer* constantBuffer)
{
	/*DX11ConstantBuffer* deviceConstantBuffer = (DX11ConstantBuffer*)constantBuffer;

	m_immediateContext->VSSetConstantBuffers(slot, 1, &deviceConstantBuffer->m_d3dBuffer);*/
}

void Device::SetPixelConstantBuffer(const UINT slot, ConstantBuffer* constantBuffer)
{
	/*DX11ConstantBuffer* deviceConstantBuffer = (DX11ConstantBuffer*)constantBuffer;

	m_immediateContext->PSSetConstantBuffers(slot, 1, &deviceConstantBuffer->m_d3dBuffer);*/
}

void Device::SetTopology(Topology topology)
{
	/*D3D_PRIMITIVE_TOPOLOGY dxTopology = D3D_PRIMITIVE_TOPOLOGY_UNDEFINED;
	switch (topology)
	{
	case Topology_Points:   dxTopology = D3D_PRIMITIVE_TOPOLOGY_POINTLIST;      break;
	case Topology_TriList:  dxTopology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;   break;
	case Topology_TriStrip: dxTopology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;  break;
	case Topology_LineList: dxTopology = D3D_PRIMITIVE_TOPOLOGY_LINELIST;       break;
	default:                assert(0);                                          break;
	}
	m_immediateContext->IASetPrimitiveTopology(dxTopology);*/
}

void Device::SetPerFrameConstants()
{
	Camera* camera = GetCamera();
	
	/*{
		ConstantBufferMapHelper<PerFrameVertexConstantBuffer> vertex(this, m_perFrameVertexConstantBuffer);
	}
	SetVertexConstantBuffer(VertexConstantBufferID_PerFrame, m_perFrameVertexConstantBuffer);

	{
		ConstantBufferMapHelper<PerFramePixelConstantBuffer> pixel(this, m_perFramePixelConstantBuffer);
		PerFramePixelConstantBuffer* cb = pixel.GetData();

		cb->m_invView = DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, camera->GetViewMatrix()));
	}
	SetPixelConstantBuffer(PixelConstantBufferID_PerFrame, m_perFramePixelConstantBuffer);

#ifdef DEFERRED_LIGHTING
	m_frameViewVars->m_deferredLighting->SetPerFrameDeferredConstants(camera, (const DirectX::XMFLOAT4*)g_clearColour);
#endif*/
}

void Device::SetGlobalLights(const DirectX::XMFLOAT3& ambient, const Light* lights, const size_t numLights, const LightingConfig* lightingConfig, const bool setScissorRect)
{
	/*ConstantBuffer* lightingPixelConstantBuffer = m_lightingPixelConstantBuffer;
	const bool useDebugs = 1;

	if (lightingConfig == NULL)
		lightingConfig = &m_lightingConfig;
	else if (lightingConfig->m_customConstantBuffer)
		lightingPixelConstantBuffer = lightingConfig->m_customConstantBuffer;

	assert(numLights == lightingConfig->m_numLights); // TODO: ultimately we could fill remainder (currently only done in Scene::SetSceneLights)

	D3D11_RECT scissorRect;
	{
		ConstantBufferMapHelper<LightingPixelConstantBuffer> pixel(this, lightingPixelConstantBuffer);
		LightingPixelConstantBuffer* cb = pixel.GetData();

		Camera* camera = GetCamera();

		DirectX::XMMATRIX viewMatrixRotation = camera->GetViewMatrix();
		viewMatrixRotation.r[3] = DirectX::g_XMIdentityR3; // clear out the translation

														   // calculate values to restore z buffer depth to scene depth, see "ProjectionA = " in https://mynameismjp.wordpress.com/2010/09/05/position-from-depth-3/
		float zNear = camera->GetZNear();
		float zFar = camera->GetZFar();

		cb->m_depthPlanes.x = zFar / (zFar - zNear);
		cb->m_depthPlanes.y = (-zFar * zNear) / (zFar - zNear);

		cb->m_specPowerRange.x = s_specPowerRangeMin;
		cb->m_specPowerRange.y = s_specPowerRangeMax;

		cb->m_ambient = SRGBiseColour(ambient);

		for (unsigned int i = 0, mask = 1; i < lightingConfig->m_numLights; ++i, mask <<= 1)
		{
			const Light& srcLight = lights[i];
			LightData& dstLightData = cb->m_lights[i];

			assert(srcLight.m_isPoint == ((lightingConfig->m_lightFlagsPoint & mask) == mask)); // TODO: ultimately we could fill remainder

			if (srcLight.m_isPoint)
			{
				// transform position to view space
				DirectX::XMVECTOR pos = DirectX::XMLoadFloat3(&srcLight.m_vector);
				pos = DirectX::XMVector3TransformCoord(pos, camera->GetViewMatrix());
				DirectX::XMStoreFloat3(&dstLightData.m_lightPosDir, pos);

				scissorRect = CalcScissorRect(dstLightData.m_lightPosDir, lights[i].m_radius);

				dstLightData.m_lightInvRadiusSquare = 1.0f / (srcLight.m_radius * srcLight.m_radius);
			}
			else
			{
				DirectX::XMVECTOR vec = DirectX::XMLoadFloat3(&srcLight.m_vector);
				vec = DirectX::XMVector3Normalize(vec);

				if (srcLight.m_worldSpaceDirectional)
					vec = DirectX::XMVector3TransformCoord(vec, viewMatrixRotation);

				DirectX::XMStoreFloat3(&dstLightData.m_lightPosDir, vec);
			}

			dstLightData.m_lightColour = SRGBiseColour(lights[i].m_colour);

#ifdef LIGHT_RENDER_MARKERS
			DebugRenderLight(srcLight, camera);
#endif
		}
	}
	SetPixelConstantBuffer(PixelConstantBufferID_Lighting, lightingPixelConstantBuffer);

	if (setScissorRect)
	{
		assert(lightingConfig->m_numLights == 1);

		if (lightingConfig->m_lightFlagsPoint == 1)
			m_immediateContext->RSSetScissorRects(1, &scissorRect);
		else
			SetDefaultScissor();
	}*/
}

void Device::SetDefaultScissor()
{
	/*m_immediateContext->RSSetScissorRects(1, &m_viewportRect);*/
}

void Device::SetDeferredLights(const Light* lights, const size_t numLights)
{
#ifdef DEFERRED_LIGHTING
	m_frameViewVars->m_deferredLighting->SetDeferredLights(lights, numLights);
#endif
}

void Device::RestoreGlobalLightingConstantBuffer()
{
	/*SetPixelConstantBuffer(PixelConstantBufferID_Lighting, m_lightingPixelConstantBuffer);*/
}

// TODO: this is excessive, we can split object from view/proj at the cost of an extra multiply in the vertex shader
void Device::BuildPerObjectVertexConstantBuffer(PerObjectVertexConstantBuffer* cb, const DirectX::XMMATRIX& worldMatrix, Camera* camera)
{
	/*cb->m_world =
		XMMatrixTranspose(worldMatrix);

	cb->m_worldView =
		XMMatrixTranspose(
			worldMatrix *
			camera->GetViewMatrix());

	cb->m_worldViewProjection =
		XMMatrixTranspose(
			worldMatrix *
			camera->GetViewMatrix() *
			camera->GetPerspectiveMatrix());*/
}

void Device::SetObjectRenderData(const ObjectRenderData& renderData)
{
	m_worldMatrix = renderData.m_worldMatrix;

	/*Camera* camera = GetCamera();

	{
		ConstantBufferMapHelper<PerObjectVertexConstantBuffer> vertex(this, m_perObjectVertexConstantBuffer);
		PerObjectVertexConstantBuffer* cb = vertex.GetData();
		BuildPerObjectVertexConstantBuffer(cb, m_worldMatrix, camera);
	}
	SetVertexConstantBuffer(VertexConstantBufferID_PerObjectGeneric, m_perObjectVertexConstantBuffer);

	{
		ConstantBufferMapHelper<PerObjectPixelConstantBuffer> pixel(this, m_perObjectPixelConstantBuffer);
		PerObjectPixelConstantBuffer* cb = pixel.GetData();
		cb->m_opacity = renderData.m_opacity;
	}
	SetPixelConstantBuffer(PixelConstantBufferID_PerObjectGeneric, m_perObjectPixelConstantBuffer);*/

	// vulkan extras: set push constants
	PushConstants pushConstants;
	memcpy(&pushConstants.model, &m_worldMatrix, sizeof(pushConstants.model));
	m_currCommandBuffer->PushConstants(m_pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, &pushConstants, sizeof(pushConstants));
}

void Device::ClearShaderResources()
{
	/*ID3D11ShaderResourceView* rtv[MaxRenderTargets];
	memset(&rtv, 0, sizeof(rtv));

	m_immediateContext->PSSetShaderResources(0, MaxRenderTargets, &rtv[0]);*/
}

void Device::SetVertexShaderResource(const UINT slot, Texture* texture, TextureSampler* sampler)
{
	/*DX11Texture* nativeTexture = (DX11Texture*)texture;
	DX11TextureSampler* nativeSampler = (DX11TextureSampler*)sampler;

	m_immediateContext->VSSetShaderResources((UINT)slot, 1, &nativeTexture->m_shaderResourceView);
	m_immediateContext->VSSetSamplers((UINT)slot, 1, &nativeSampler->m_samplerState);*/
}

void Device::SetPixelShaderResource(const UINT slot, Texture* texture, TextureSampler* sampler)
{
	/*if (texture == NULL)
	{
		texture = m_nullTexture;
		sampler = m_nullSampler;
	}

	DX11Texture* nativeTexture = (DX11Texture*)texture;
	DX11TextureSampler* nativeSampler = (DX11TextureSampler*)sampler;

	m_immediateContext->PSSetShaderResources((UINT)slot, 1, &nativeTexture->m_shaderResourceView);
	m_immediateContext->PSSetSamplers((UINT)slot, 1, &nativeSampler->m_samplerState);*/
}

void Device::SetMaterial(Material* material)
{
	/*assert(material);

	for (unsigned int i = 0; i < num_MaterialSlotID; ++i)
	{
		const MaterialSlotData* slotData = material->GetMaterialSlotData((MaterialSlotID)i);

		if (slotData)
		{
			SetPixelShaderResource(i, slotData->m_texture, slotData->m_sampler);
		}
	}*/
}

void Device::PushBlendState(BlendState* state)
{
	/*DX11BlendState* deviceState = (DX11BlendState*)state;

	m_blendStateStack.push_back(state);
	m_immediateContext->OMSetBlendState(deviceState->m_state, NULL, 0xffffffff);*/
}

void Device::PopBlendState()
{
	/*m_blendStateStack.pop_back();

	assert(m_blendStateStack.size());
	BlendState* state = m_blendStateStack.back();
	DX11BlendState* deviceState = (DX11BlendState*)state;

	m_immediateContext->OMSetBlendState(deviceState->m_state, NULL, 0xffffffff);*/
}

void Device::PushRasteriserState(RasteriserState* state)
{
	/*DX11RasteriserState* deviceState = (DX11RasteriserState*)state;

	m_rasteriserStateStack.push_back(state);
	m_immediateContext->RSSetState(deviceState->m_state);*/
}

void Device::PopRasteriserState()
{
	/*m_rasteriserStateStack.pop_back();

	assert(m_rasteriserStateStack.size());
	RasteriserState* state = m_rasteriserStateStack.back();
	DX11RasteriserState* deviceState = (DX11RasteriserState*)state;

	m_immediateContext->RSSetState(deviceState->m_state);*/
}

void Device::PushDepthStencilState(DepthStencilState* state, unsigned int stencilRef)
{
	/*DX11DepthStencilState* deviceState = (DX11DepthStencilState*)state;

	DepthStencilStateAndStencilRef data;
	data.m_state = state;
	data.m_stencilRef = stencilRef;
	m_depthStencilStateStack.push_back(data);

	m_immediateContext->OMSetDepthStencilState(deviceState->m_state, stencilRef);*/
}

void Device::PopDepthStencilState()
{
	/*m_depthStencilStateStack.pop_back();

	assert(m_depthStencilStateStack.size());

	DepthStencilStateAndStencilRef& state = m_depthStencilStateStack.back();
	DX11DepthStencilState* deviceState = (DX11DepthStencilState*)state.m_state;
	UINT stencilRef = state.m_stencilRef;

	m_immediateContext->OMSetDepthStencilState(deviceState->m_state, state.m_stencilRef);*/
}

void Device::PushDebugEvent(const char* text)
{
	/*if (m_annotation)
	{
		const size_t bufferCount = 256;
		wchar_t buffer[bufferCount];
		size_t numConverted;
		mbstowcs_s(&numConverted, buffer, text, bufferCount);

		m_annotation->BeginEvent(buffer);
	}*/

#ifdef DEBUG_USE_DEBUG_MARKER_VECTOR
	m_debugMarkers.push_back(text);
#endif
}

void Device::PopDebugEvent()
{
	/*if (m_annotation)
		m_annotation->EndEvent();*/

#ifdef DEBUG_USE_DEBUG_MARKER_VECTOR
	m_debugMarkers.pop_back();
#endif
}

void Device::BeginScenePass(const SceneRenderPass sceneRenderPass)
{
	m_debugWireframe = (GetAsyncKeyState('Z') != 0); // TODO: move to start of frame, or something

	if (m_debugWireframe)
		PushRasteriserState(m_wireframeRasteriserState);
}

void Device::EndScenePass()
{
	if (m_debugWireframe)
		PopRasteriserState();
}

bool Device::IsScenePassWireframe()
{
	return m_debugWireframe;
}

void Device::Draw(UINT vertexCount, UINT startVertexLocation)
{
	/*m_immediateContext->Draw(vertexCount, startVertexLocation);*/
}

void Device::DrawIndexed(UINT vertexCount, UINT startIndexLocation, UINT baseVertexLocation)
{
	/*m_immediateContext->DrawIndexed(vertexCount, startIndexLocation, baseVertexLocation);*/
	m_currCommandBuffer->DrawIndexed(vertexCount); // am i actually getting a vertex count or index count?
}

void Device::DrawUnitSphere(const DirectX::XMMATRIX matrix)
{
	/*m_noGBufferUnitSphere->Render(this, matrix);*/
}

void Device::CopyTexture(Texture* src, Texture* dst)
{
	/*DX11Texture* dxDst = (DX11Texture*)dst;
	DX11Texture* dxSrc = (DX11Texture*)src;

	assert(dst->GetType() == Texture::RenderTarget || dst->GetType() == DX11Texture::Type_Readable);

	m_immediateContext->CopyResource(dxDst->m_resource, dxSrc->m_resource);*/
}

void Device::ApplyDeferredLighting()
{
#ifdef DEFERRED_LIGHTING
	m_frameViewVars->m_deferredLighting->ApplyLighting(
		m_frameViewVars->m_renderTargetTexture,
		m_frameViewVars->m_depthStencilTexture);
#endif
}

void Device::Present()
{
	StubDrawEnd();
	/*
#ifdef NDEBUG
#else
	if (m_depthStencilStateStack.size() != 1)
	{
		char buf[256];
		for (std::vector<DepthStencilStateAndStencilRef>::const_iterator iter = m_depthStencilStateStack.begin(); iter != m_depthStencilStateStack.end(); ++iter)
		{
			const DepthStencilStateAndStencilRef& ref = *iter;
			DepthStencilState* state = ref.m_state;
			DX11DepthStencilState* dxState = (DX11DepthStencilState*)state;

			GetDebugObjectName(dxState->m_state, buf, sizeof(buf));
		}
		assert(false);
	}
#endif

	m_effectStack->Render(this);

	// render anything which should happen after the deferred render (eg. debug things)
	{
		ScopedDebugEvent overlay(this, "Debug overlay");

		// TODO: possibly SetRenderTargets() should ALWAYS do this?
		ClearShaderResources();

		// explicitly set back buffer and depth stencil
		Texture* mrt[] = { m_backBuffer };
		SetRenderTargets(mrt, ARRAY_SIZE(mrt), m_mainDepthStencilTexture);

		//PushDepthStencilState(m_debugDepthStencilState, 0); // debugs render without depth test

		Line::RenderAll();
		Locators::RenderAll();
		Text::RenderAll();

		PushRasteriserState(m_wireframeRasteriserState);
		Sphere::RenderAll();
		PopRasteriserState();

		//PopDepthStencilState();
	}

#ifdef DEBUG_DISABLE_FPS_CAP
	m_swapChain->Present(0, 0);
#else
	m_swapChain->Present(1, 0);
#endif
*/
}

void Device::SetSunPosition(const DirectX::XMFLOAT3& sunPosition, float radius)
{
#ifdef GOD_RAYS
	m_godRays->SetSunPosition(sunPosition, radius);
#endif
}

void Device::RebuildAllShaders()
{
	Log("Rebuilding shaders...\n");

	Mesh::RebuildAllShaders(this);

#ifdef DEFERRED_LIGHTING
	m_mainDeferredLighting->RebuildShaders(this);
#endif

	FullScreenEffect::RebuildAllShaders(this);
}

ScopedDebugEvent::ScopedDebugEvent(class Device* device, const char* text)
{
#ifdef DEBUG_USE_EVENT_MARKERS
	m_device = device;
	m_device->PushDebugEvent(text);
#endif
}

ScopedDebugEvent::~ScopedDebugEvent()
{
#ifdef DEBUG_USE_EVENT_MARKERS
	m_device->PopDebugEvent();
#endif
}
