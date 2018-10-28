#pragma once

friend class VulkanGenericBuffer;
friend class VulkanPipelineState;
friend class VulkanTexture;
friend class VulkanTextureSampler;
friend class VulkanMaterial;

void StubDrawBegin();
void StubDrawEnd();
void UpdateUniformBuffers(uint32_t currentImage);
void CreateVertexBuffer(const Vertex* pVertices, size_t numVertices, Buffer& vertexBuffer);
void CreateIndexBuffer(const std::vector<uint16_t>& indices, Buffer& indexBuffer);

void InitSwapChain();
void DoneSwapChain();
void RecreateSwapChain();

void InitDepthResources();
void DoneDepthResources();

void InitRenderPass();
void DoneRenderPass();

void InitDescriptorSetLayout();
void DoneDescriptorSetLayout();

void InitUniformBuffers();
void DoneUniformBuffers();

void InitDescriptorPool();
void DoneDescriptorPool();

void InitDescriptorSets();
void DoneDescriptorSets();

void InitGraphicsPipeline();
void DoneGraphicsPipeline();

void InitCommandBuffers();
void DoneCommandBuffers();
void BeginRecordCommandBuffer(CommandBuffer* commandBuffer, VkFramebuffer vkFramebuffer/*, VkDescriptorSet vkGlobalDescriptorSet, VkDescriptorSet vkTempMaterialDescriptorSet*/);
void EndRecordCommandBuffer(CommandBuffer* commandBuffer);
void QueuePassCommands(CommandBuffer* commandBuffer/*, VkDescriptorSet vkGlobalDescriptorSet, VkDescriptorSet vkTempMaterialDescriptorSet*/);

VkShaderModule CreateShaderModule(const char* name);

void BindDescriptorSet(DescriptorSet* descriptorSet);

Instance* m_instance;
WindowSurface* m_windowSurface;
VkPhysicalDevice m_foundPhysicalDevice;
LogicalDevice* m_logicalDevice;
SwapChain* m_swapChain;

CommandPool* m_mainCommandPool;
CommandPool* m_tempCommandPool;
CommandBuffer* m_tempCommandBuffer;

VkRenderPass m_renderPass;
DescriptorSetLayout m_globalDescriptorSetLayout, m_materialDescriptorSetLayout;

VkPipelineLayout m_pipelineLayout;
PipelineState* m_graphicsPipeline;

std::vector<Buffer> m_uniformBuffers;
DescriptorSet m_globalDescriptorSet/*, m_tempMaterialDescriptorSet*/;
DescriptorPool m_globalDescriptorPool, m_materialDescriptorPool;
Material* m_tempMaterial;

const int MaxMaterials = 256;
const int MaxMaterialSamplers_Vert = 2;
const int MaxMaterialSamplers_Frag = 2;
const int MaxMaterialSamplers_Total = MaxMaterialSamplers_Vert + MaxMaterialSamplers_Frag;

Image m_depthImage;
ImageView m_depthImageView;

Buffer m_vertexBuffer, m_indexBuffer;
/*Image m_image;
ImageView m_imageView;
ImageSampler m_imageSampler;*/

HWND m_hWnd;
bool m_frameBufferResized;

// temp placement
struct UniformBuffer
{
	glm::mat4 view;
	glm::mat4 proj;
};

struct PushConstants
{
	glm::mat4 model;
};

//
enum DescriptorSets
{
	DescriptorSet_Global,
	DescriptorSet_Material,
};

enum GlobalDescriptorSetBindings
{
	GlobalDescriptorSetBinding_VertGlobalUniforms, // view & proj
};

enum MaterialDescriptorSetBindings
{
	MaterialDescriptorSetBinding_FragMaterialUniforms,
	MaterialDescriptorSetBinding_FragDiffuse,
};

// per frame status
int m_acquiredImageIndex;
CommandBuffer* m_currCommandBuffer;
VkPipeline m_currPipeline;
