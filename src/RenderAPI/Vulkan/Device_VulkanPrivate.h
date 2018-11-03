// included in 'private' section of Device.h
#pragma once

friend class VulkanGenericBuffer;
friend class VulkanPipelineState;
friend class VulkanTexture;
friend class VulkanTextureSampler;
friend class VulkanMaterial;
friend class VulkanShaderCode;

void StubDrawBegin();
void StubDrawEnd(bool isQuitting);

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

void InitGlobalPipelineLayout();
void DoneGlobalPipelineLayout();

void InitCommandBuffers();
void DoneCommandBuffers();
void BeginRecordCommandBuffer(CommandBuffer* commandBuffer, VkFramebuffer vkFramebuffer);
void EndRecordCommandBuffer(CommandBuffer* commandBuffer);

void BindDescriptorSet(DescriptorSetChain* descriptorSet);

void VulkanMatrix_BeginFrame();
void VulkanMatrix_EndFrame();

Instance* m_instance;
WindowSurface* m_windowSurface;
VkPhysicalDevice m_foundPhysicalDevice;
LogicalDevice* m_logicalDevice;
SwapChain* m_swapChain;

CommandPool* m_mainCommandPool;
CommandPool* m_tempCommandPool;
CommandBuffer* m_tempCommandBuffer;

VkRenderPass m_renderPass;

VkPipelineLayout m_globalPipelineLayout;


static const int MaxMaterials = 256;
static const int MaxMaterialSamplers_Frag = 8;
static const int MaxMaterialSamplers_Vert = 8;
static const int MaxMaterialSamplers_Total = MaxMaterialSamplers_Vert + MaxMaterialSamplers_Frag;

Image m_depthImage;
ImageView m_depthImageView;

HWND m_hWnd;
bool m_frameBufferResized;

// temp placement
struct VertGlobalUniforms
{
	glm::mat4 view;
	glm::mat4 proj;
};

// TODO: is there any point in trying to reflect LightData and LightingUniforms from the shader to generated headers? << dx11 portable?

static const int MaxObjectsPerScene = 256;
struct PerObjectData
{
    glm::mat4 model;
    glm::mat4 modelView;
    glm::mat4 modelViewProj;
};
static const size_t TotalPerObjectDataSize = sizeof(PerObjectData) * MaxObjectsPerScene;

struct PushConstants
{
    unsigned int objectIndex;
};

//
enum DescriptorSets
{
	DescriptorSet_Global,
	DescriptorSet_Material,
    DescriptorSet_Lighting,

    num_DescriptorSet
};
DescriptorSetLayout m_descriptorSetLayout[num_DescriptorSet];
DescriptorPool m_descriptorPool[num_DescriptorSet];
DescriptorSetChain m_globalDescriptorSetChain, m_lightingDescriptorSetChain;

enum GlobalDescriptorSetBindings
{
	GlobalDescriptorSetBinding_VertGlobalUniforms, // view & proj
    GlobalDescriptorSetBinding_ObjectMatrixUniforms,

    num_GlobalDescriptorSetBinding
};

enum MaterialDescriptorSetBindings
{
    // although it's weird to have the uniforms at the end (complicating renumbering), it does mean that fragment slots line up with GenericMaterialSlotID
    MaterialDescriptorSetBinding_FragFirstMaterialSlotTexture,
    MaterialDescriptorSetBinding_VertFirstMaterialSlotTexture   = MaterialDescriptorSetBinding_FragFirstMaterialSlotTexture + MaxMaterialSamplers_Frag,
    MaterialDescriptorSetBinding_FragMaterialUniforms           = MaterialDescriptorSetBinding_VertFirstMaterialSlotTexture + MaxMaterialSamplers_Vert,
};

enum LightingDescriptorSetBindings
{
    LightingDescriptorSetBinding_LightingUniforms,

    num_LightingDescriptorSetBinding
};

//std::vector<Buffer> m_vertGlobalUniformChain, m_lightingGlobalUniformChain;
TypedUniformBufferChain<VertGlobalUniforms> m_vertGlobalUniformChain;
TypedUniformBufferChain<LightingPixelConstantBuffer> m_lightingGlobalUniformChain; // TODO: LightingPixelConstantBuffer not a great name for vulkan :P
UniformBufferChain m_objectMatrixUniforms;

unsigned int m_nextObjectIndex;
PerObjectData* m_mappedObjectData;

// per frame status
int m_acquiredImageIndex;
CommandBuffer* m_currCommandBuffer;
VkPipeline m_currPipeline;

Buffer m_stagingBuffer;