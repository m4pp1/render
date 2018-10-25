varying vertex formats
any variation requires a new VkPipelineVertexInputStateCreateInfo
note that the vertex buffer does not need to know its format (just its stride)
	ok, we've created vertexSetup, our shader input
	so now call
	    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));


	+		[0]	{m_semantic=Semantic_Position (0x00000000) m_semanticIndex=0x00000000 m_format=Format_Float3 (0x00000001) }	VertexLayoutSetup::Element
	+		[1]	{m_semantic=Semantic_TexCoord (0x00000001) m_semanticIndex=0x00000000 m_format=Format_Float2 (0x00000000) }	VertexLayoutSetup::Element
	+		[2]	{m_semantic=Semantic_Normal (0x00000002) m_semanticIndex=0x00000000 m_format=Format_Float3 (0x00000001) }	VertexLayoutSetup::Element
	+		[3]	{m_semantic=Semantic_BiNormal (0x00000003) m_semanticIndex=0x00000000 m_format=Format_Float3 (0x00000001) }	VertexLayoutSetup::Element
	+		[4]	{m_semantic=Semantic_Tangent (0x00000004) m_semanticIndex=0x00000000 m_format=Format_Float3 (0x00000001) }	VertexLayoutSetup::Element

	tbh, we can /probably/ ignore the vertex and pixel shader for now

	our vertex layout in my shader is
	layout(location = 0) in vec3 inPosition;
	layout(location = 1) in vec3 inColor;
	layout(location = 2) in vec2 inTexCoord;



VkDescriptorSetLayout m_descriptorSetLayout
	bindings
		uboLayoutBinding
		samplerLayoutBinding

VkDescriptorPool
	poolSizes[] # effectively: from bindings. if we can agree on a common set of bindings, or common binding types, this is manageable

std::vector<VkDescriptorSet> m_descriptorSets # one per swap chain index
	[0]
		VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER
		VkDescriptorBufferInfo: buffer and offset
	[1]
		VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER
		VkDescriptorImageInfo: imageView and sampler
	i suppose when i have dynamic material properties in these
	then we need unique DescriptorSets to make sure the right one is used on the right frame

VkPipelineLayoutCreateInfo m_pipelineLayout
	[ext] VkDescriptorSetLayout m_descriptorSetLayout
	VkPushConstantRange[] ranges

VkGraphicsPipelineCreateInfo
	VkPipelineShaderStageCreateInfo stages[] # vp, fp
	VkPipelineVertexInputStateCreateInfo vertexInputInfo # vertex format
		VkVertexInputBindingDescription bindingDescription << fixed until have have instancing
		VkVertexInputAttributeDescription attributeDescriptions[]
	VkPipelineInputAssemblyStateCreateInfo inputAssembly # topolgy
	VkPipelineViewportStateCreateInfo viewportState
		VkViewport viewport # dimensions
		VkRect2D scissor
	VkPipelineRasterizationStateCreateInfo rasterizer # fill, cull, depthbias etc
	VkPipelineMultisampleStateCreateInfo multisampling
	VkPipelineColorBlendStateCreateInfo colorBlending
		VkPipelineColorBlendAttachmentState colorBlendAttachment
	VkDynamicState dynamicStates
	VkPipelineDepthStencilStateCreateInfo depthStencil
	[ext] VkPipelineLayoutCreateInfo m_pipelineLayout
	[ext] VkRenderPass m_renderPass

BeginRecordCommandBuffer(m_descriptorSets[imageIndex])
	commandBuffer->BindPipeline(m_graphicsPipeline);
	commandBuffer->BindDescriptorSets(
		m_pipelineLayout, // descriptor sets can be used with any pipeline
		0, // first set index
		1, // number of sets
		&vkDescriptorSet);





https://developer.samsung.com/game/usage
- "We recommend using a pool of descriptors per swap index to simplify resource synchronization and facilitate descriptor sharing between draws with the same bindings"
  "descriptor set and buffer management strategies should be considered very carefully to avoid modification of in-flight descriptors"
  ie. one pool per swap index, as well as descriptors per swap index
- also talks about pipeline caches, and persisting one accross runs
- pipeline derivatives are conisdered a user convenience, you don't get a perf benefit from them
- mark per-draw buffer updates BUFFER_DYNAMIC and set offsets in vkCmdBindDescriptorSets() call (or avoid dynamic)
- "position attributes should be stored in a separate buffer to all other attributes"
- avoid per-frame UB allocations, reuse buffers
- "To avoid redundant transfers, uniform buffer memory should be allocated with VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT set."
  - staging buffer requires an extra copy (this suprises me, i'd think HOST_VISIBLE was bad)
    ^ ah, only on devices with unified memory
  - HOST_COHERENT they're more bothered about
- "Specialization constants are static values that can be set at pipeline creation time (when SPIR-V binaries are compiled)."
  "If you can define execution paths at SPIR-V generation time, generate dedicated SPIR-V for the execution path (for example, by #define in GLSL). 
   Otherwise, use Specialization Constants at SPIR-V pipeline creation time"
- "When available specialized offset mechanisms, such as dynamic uniform buffer offsets, should be preferred over push constants"
  although
  "If uniform data is updated at a higher frequency, for example per-draw, consider push constants instead of dynamic uniform buffer offsets"
  so i reckon i'm ok there
- "Secondary command buffers must be committed to a primary command buffer after they have been built. 
   However, in some implementations, the GPU requires all commands in a render pass to belong to a single contiguous block of memory - 
   in which case, the Vulkan drivers for these GPUs need to memcpy() the secondary command buffers to a primary command buffer before the commands are executed. 
   Because of this overhead, we recommend preferring primary command buffers to secondary command buffers"
- good clearing recommendations

Mat & DS abstraction working
split UBO
split files


separating global state from per-material state

split several things into 'global' and 'tempMaterial' descriptor sets
- DescriptorSetLayout: UBO and shader use. per-binding is: type (ubo/sampler), stage (vert/frag)
- DescriptorPool: how many of each type of type we need for a pool
- DescriptorSet (needs DescriptorSetLayout): an instance of a DescriptorSetLayout, with actual bindings applied (eg. image pointers)
we still currently just have one
- PipelineLayout (needs both DescriptorSetLayouts): DSL layout inputs
- Pipeline (PipelineLayout, RenderPass): state for rendering


DescriptorSetLayout
	struct Bindings
	{
		std::vector<VkDescriptorSetLayoutBinding> m_bindings;
		void AddUniformBuffers(int index, int count, VkShaderStageFlagBits stage);
		void AddSamplerLayouts(int index, int count, VkShaderStageFlagBits stage);
	};

	void Init(const std::vector<Binding>& bindings);
	void Done();

	VkDescriptorSetLayout m_vkDescriptorSetLayout;

DescriptorPool
	struct PoolSizes
	{
		std::vector<VkDescriptorPoolSize> m_poolSizes;
		void AddUniformBuffers(size_t count);
		void AddSamplerLayouts(size_t count);
	};

	void Init(const PoolSizes& pairs);
	void Done();

	VkDescriptorPool m_vkDescriptorPool;

DescriptorSet
	struct DescriptorWrites
	{
		std::vector<VkWriteDescriptorSet> m_writes;
		std::vector<VkDescriptorBufferInfo> m_buffers;
		std::vector<VkDescriptorImageInfo> m_images;

		void SetUniformBuffer(int bindingIndex, VkBuffer buffer, int offset, int size);
		void SetImage(VkSampler sampler, VkImageView m_imageView, VkImageLayout m_layout);
	};

	void Init(const DescriptorSetLayout& vkDescriptorSetLayout, size_t numSwapIndex);
	void Write(const DescriptorWrites& descriptorWrites);
	void Done();

	std::vector<VkDescriptorSet> m_descriptorSets;


Invalid Buffer Object 0x7ffc37b37c48. The Vulkan spec states: buffer must be a valid VkBuffer handle (https://www.khronos.org/registry/vulkan/specs/1.1-extensions/html/vkspec.html#VUID-VkDescriptorBufferInfo-buffer-parameter)
Exception thrown: read access violation.
buffer_state was nullptr.

Descriptor[SetLayout|Pool|Set] abstractions

- slightly sucks we need to init each DS (but the pointers do vary)
- tbh i'm not entirely sure how well this will work for multiple textures
- turns out i don't have material uniforms yet, so used same UBO in both DescriptorSets


soooo, things to do
- try multiple textures in stubbed code
- start on state code
- more flexible vertex buffers (tbh, that's a part of state really)


OBJ ERROR : For device 0x2b6ff43c000, DeviceMemory object 0x3d has not been destroyed. The Vulkan spec states: All child objects created on device must have been destroyed prior to destroying device (https://www.khronos.org/registry/vulkan/specs/1.1-extensions/html/vkspec.html#VUID-vkDestroyDevice-device-00378)
LEAK! see previous line for resource, see below for callstack
  @00007ff782906e30 LogicalDevice::Alloc (c:\src\render\src\sdk\vulkan\abstractions\logicaldevice.cpp#113)
  @00007ff7828c2f00 Buffer::InitBase (c:\src\render\src\sdk\vulkan\abstractions\buffer.cpp#57)
  @00007ff7828c2da0 Buffer::Init (c:\src\render\src\sdk\vulkan\abstractions\buffer.cpp#19)
  @00007ff782946550 VulkanGenericBuffer::VulkanGenericBuffer (c:\src\render\src\sdk\vulkan\device_vulkanbuffer.cpp#14)
  @00007ff782946710 VulkanVertexBuffer::VulkanVertexBuffer (c:\src\render\src\sdk\vulkan\device_vulkanbuffer.cpp#28)
  @00007ff782946ee0 Device::CreateVertexBuffer (c:\src\render\src\sdk\vulkan\device_vulkanbuffer.cpp#44)
  @00007ff782842250 AssImpLoadMesh (c:\src\render\src\loader\assimp\assimpmeshloader.cpp#263)
  @00007ff782849080 RecursiveImport (c:\src\render\src\loader\assimp\assimpsceneloader.cpp#67)
  @00007ff782849080 RecursiveImport (c:\src\render\src\loader\assimp\assimpsceneloader.cpp#103)
  @00007ff782848a00 AssImpLoadScene (c:\src\render\src\loader\assimp\assimpsceneloader.cpp#154)
  @00007ff7828aada0 Resources::Load (c:\src\render\src\resources\resources.cpp#120)
  @00007ff7828be9d0 Scene::Import (c:\src\render\src\scene\scene.cpp#110)
  @00007ff78289f370 wWinMain (c:\src\render\src\render.cpp#412)
  @00007ff7829828e0 invoke_main (f:\dd\vctools\crt\vcstartup\src\startup\exe_common.inl#118)
  @00007ff782982690 __scrt_common_main_seh (f:\dd\vctools\crt\vcstartup\src\startup\exe_common.inl#253)
  @00007ff782982670 __scrt_common_main (f:\dd\vctools\crt\vcstartup\src\startup\exe_common.inl#296)
  @00007ff782982920 wWinMainCRTStartup (f:\dd\vctools\crt\vcstartup\src\startup\exe_wwinmain.cpp#17)
  @00007ffd274a3020 BaseThreadInitThunk
  @00007ffd296f1440 RtlUserThreadStart

if i can make a single DescriptorSetLayout to cover everything, then all Pipelines will be compatible
- so, i already have m_globalDescriptorSetLayout

DX11Texture : public Texture
    ID3D11ShaderResourceView* m_shaderResourceView;
    ID3D11Resource* m_resource;

DX11TextureSampler : public TextureSampler

Material

broad brief:
- really we should try and broaden Material so that everything can use it (it's basically our DescriptorSet)
  so it needs to have a flexible amount of constant buffer (probably split by vp/fp for dx11).
- we might want to make a BasicMaterial which has: all the stuff i have in the PCBD and all the usual slots

// don't think we need MaterialSlotData any more. what is referring to the: texture, sampler, uv channel, "x2bias"

// MaterialTextureSetup exists already and is pretty much ok. m_uvSource becomes our samplerIndex

// - MaterialSetup *does* currently contain: m_cullMode, m_forceTransparent
//   those are parts of the pipeline state, so that has to move   
// - MaterialSetup doesn't contain the Textures, Textures are assigned afterwards (into MaterialSlotData)
//   this needs fixing
class MaterialSetup
{
	size_t 	m_numVertUniformBytes;
	size_t	m_numFragUniformBytes;
	std::vector<MaterialTextureSetup>	m_vertTextures;	// m_uvSource still makes sense in this context
	std::vector<MaterialTextureSetup>	m_fragTextures;
};

// - Material currently takes a MaterialSetup
//   and then creates its own VCB and PCB
//   clearly these need to be part of the DescriptorSet
//   so shouldn't be created there
// - definitely MaterialSlotData accessors go
// - PreRender and PostRender() should really go, because none of the things its setting make sense any more.
//   clearly the states go, as they are pipelinestate
//   so that only leaves setting the VCB/PCB which is definitely device specific
// - the constant buffers become dx11 specific
// - i guess GetSceneRenderPass() can stay
class Material
{
};

// this is where we start adding in helpful defaults
class StandardMaterial
{
	// MaterialSlotID moves here
	// the vcb and pcb can come here, though the upload mechanism must change
};