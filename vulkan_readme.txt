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

#if 0 // MAT_TODO:


vkUpdateDescriptorSets() failed write update validation for Descriptor Set 0x31 with error: Attempting write update to descriptor set 0000000000000031 binding #0 with type VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER but update type is VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER. The Vulkan spec states: descriptorType must match the type of dstBinding within dstSet (https://www.khronos.org/registry/vulkan/specs/1.1-extensions/html/vkspec.html#VUID-VkWriteDescriptorSet-descriptorType-00319)
Exception thrown at 0x00007FFCD949CBC3 (VkLayer_core_validation.dll) in render.exe: 0xC0000005: Access violation reading location 0x0000000000000000.

so, when we made the descriptor set layout...
		bindings.AddUniformBuffers(MaterialDescriptorSetBinding_FragMaterialUniforms, 1, VK_SHADER_STAGE_FRAGMENT_BIT);
		bindings.AddSamplerLayouts(MaterialDescriptorSetBinding_FragDiffuse, MaxMaterialSamplers_Vert, VK_SHADER_STAGE_VERTEX_BIT);
		bindings.AddSamplerLayouts(MaterialDescriptorSetBinding_FragDiffuse, MaxMaterialSamplers_Frag, VK_SHADER_STAGE_FRAGMENT_BIT);
		m_materialDescriptorSetLayout.Init(m_logicalDevice->GetDevice(), bindings);

###
Unable to allocate 3 descriptorSets from pool 0x2d. This pool only has 0 descriptorSets remaining. The Vulkan spec states: descriptorSetCount must not be greater than the number of sets that are currently available for allocation in descriptorPool (https://www.khronos.org/registry/vulkan/specs/1.1-extensions/html/vkspec.html#VUID-VkDescriptorSetAllocateInfo-descriptorSetCount-00306)
Unable to allocate 3 descriptors of type VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER from pool 0x2d. This pool only has 0 descriptors of this type remaining. The Vulkan spec states: descriptorPool must have enough free descriptor capacity remaining to allocate the descriptor sets of the specified layouts (https://www.khronos.org/registry/vulkan/specs/1.1-extensions/html/vkspec.html#VUID-VkDescriptorSetAllocateInfo-descriptorPool-00307)
Assertion failed!

		DescriptorPool::PoolSizes poolSizes(m_swapChain->GetNum());
		poolSizes.AddUniformBuffers(1);
		poolSizes.AddSamplerLayouts(MaxMaterialSamplers_Total);

		m_materialDescriptorPool.Init(m_logicalDevice->GetDevice(), poolSizes);

ok, i think i've misunderstood DescriptorPool, 
it's just how many of each resource we need - ie. the layout is irrelevant



Unable to allocate 3 descriptorSets from pool 0x2d. This pool only has 0 descriptorSets remaining. The Vulkan spec states: descriptorSetCount must not be greater than the number of sets that are currently available for allocation in descriptorPool (https://www.khronos.org/registry/vulkan/specs/1.1-extensions/html/vkspec.html#VUID-VkDescriptorSetAllocateInfo-descriptorSetCount-00306)
Assertion failed!

afaik we've created
pools
InitDescriptorPool
- m_globalDescriptorPool
	a single uniform buffer (* numSwapIndex)
- m_materialDescriptorPool
+		[0]	{type=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER (6) descriptorCount=768 }	VkDescriptorPoolSize
+		[1]	{type=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER (1) descriptorCount=3072 }	VkDescriptorPoolSize
descriptorsets
- InitDescriptorSets
  - creates m_globalDescriptorSet for 3 swaps and writes them
  - CreateMaterial(temp)
- temp material (3 material slots)
  - VulkanMaterial creates an m_descriptorSet for m_materialDescriptorSetLayout in m_materialDescriptorPool with numSwapImages 3
    - calls DescriptorSet::Init() to fill 3 descriptor sets
- custom material (3 slots)
  - VulkanMaterial
    - calls DescriptorSet::Init(), supplying the m_aterialDescriptorSetLayout and the m_materialDescriptorPool

m_globalDescriptorPool = {m_vkDescriptorPool=0x000000000000002c {...} }
m_materialDescriptorPool = {m_vkDescriptorPool=0x000000000000002d {...} }
		poolInfo.maxSets = (uint32_t)poolSizes.m_chainSize; // to be able to free individual descriptor sets, set VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT in flags

###

problem loading files (has bad path)
Device::CreateTexture() in dx11 
Device::LoadTexture()

###

descriptorSet #0 being bound is not compatible with overlapping descriptorSetLayout at index 0 of pipelineLayout 0x14 due to: DescriptorSetLayout 0000000000000012 has 1 descriptors, but DescriptorSetLayout 0000000000000013, which comes from pipelineLayout, has 3 descriptors.. The Vulkan spec states: Each element of pDescriptorSets must have been allocated with a VkDescriptorSetLayout that matches (is the same as, or identically defined as) the VkDescriptorSetLayout at set n in layout, where n is the sum of firstSet and the index into pDescriptorSets (https://www.khronos.org/registry/vulkan/specs/1.1-extensions/html/vkspec.html#VUID-vkCmdBindDescriptorSets-pDescriptorSets-00358)
descriptorSet #2 being bound is not compatible with overlapping descriptorSetLayout at index 2 of pipelineLayout 0x14 due to: VkPipelineLayout (0000000000000014) only contains 2 setLayouts corresponding to sets 0-1, but you're attempting to bind set to index 2. The Vulkan spec states: Each element of pDescriptorSets must have been allocated with a VkDescriptorSetLayout that matches (is the same as, or identically defined as) the VkDescriptorSetLayout at set n in layout, where n is the sum of firstSet and the index into pDescriptorSets (https://www.khronos.org/registry/vulkan/specs/1.1-extensions/html/vkspec.html#VUID-vkCmdBindDescriptorSets-pDescriptorSets-00358)
Exception thrown at 0x00007FFCDC89ED2A (VkLayer_core_validation.dll) in render.exe: 0xC0000005: Access violation reading location 0xFFFFFFFFFFFFFFFF.

###

k, can restart a scene and load duck
duck seems to use reverse culling. where is this?
- from AI_MATKEY_TWOSIDED it has no AI_MATKEY_TWOSIDED, so i set CullMode_None (admittedly: only to a local)

teapots screw up because they don't have a UV
k, so we need potenatially a different pipeline per mesh, definitely per vertex format
so we should be gathering state for the mesh somehow (i guess some will come from the material)
then the mesh will create its layout (ultimately, we probably pool these)

###

basics of Material rework. single tex/mat only
- MaterialSetup contains everything we need to create a Material
  this includes uniforms and texture slots
- GenericMaterial will handle most imported materials (so we know the slots and uniform buffer format)
- AssImpMaterialLoader: started off, basically we just do more work in the MaterialSetup
- AssImpMeshLoader: pretty sketchy use of multi-material, idk if this will work
- some Device common code
- DescriptorPool: 
  - tbh i hadn't understood this at all, it's just pool sizes, it doesn't relate to format AT ALL
  - also we need to specify maxSets (max descriptor sets we can allocate * numSwapIndex), 
    this is totally separate from the pool sizes
- move VulkanTexture out so i can reuse in VulkanMaterial
- use stub image stuff out and use a Material instead
- fix the DescriptorPool setup
- we don't need to pass around descriptor sets everywhere now

functional todo
- i don't think i've got m_uvSource setup correctly, will need to play with multi-texture
- i've not tested uniform buffers, so they probably don't work
- probably we want Push/Pop material & fix dx11 material. also in Mesh.cpp and UnitSphere.cpp/h
- AssImpMaterialLoader
  - lots of incomplete patches
  - dx11 will need to actually send up its constant buffers
- PSKLoader butchered out
- M2MeshMaterial and W2MeshMesh butchered out
- Material*: 
  - figure out how to support wireframe and alt cull modes
  - idk if scene pass stuff will actually work
    it feels like this should be in the mesh, not the material maybe?
  - clearly lots of LEGACY stuff

"MAT_TODO:" mark a bunch of stuff which uses Material
- Text
- LandscapeSceneObject (for m_skyMaterial)
- AssImpMaterialLoader: figure out how to get the cull mode somewhere useful

###

first thing i'd like to do is get Teapots working, as it supports a couple of layouts
so i think this leads to multiple pipelines (now: maybe just create pipelie per mesh)

so, where do we store the pipeline.
i guess in the Mesh

however, how do i then toggle wireframe, for example.
i guess we can just make two Pipelines just as we made two Materials before


TODO: normalise tab/space usage


    ShaderCodeSetup vertexSetup(ShaderType_Vertex, "SimpleVertex.hlsl");
    ShaderCodeSetup pixelSetup(ShaderType_Pixel, "SimplePixel.hlsl");

ShaderCodeSetup::ShaderCodeSetup(const ShaderType type, std::string filename, const bool forceAppPath)


next
- derive a VertexLayout abstraction, per DX11VertexLayout
- use it in CreatePipelineState()

hmm
- we need a layout to create a vertex buffer?
- we need a layout to create a pipeline



class DX11VertexLayout : public VertexLayout
    ID3D11InputLayout* m_layout;
    static DX11VertexLayout* Create(ID3D11Device* device, const VertexLayoutSetup& setup, class ShaderCode* vertexShaderCode)
class DX11VertexBuffer : public VertexBuffer, public DX11Buffer
    DX11VertexBuffer(DX11VertexLayout* deviceLayout)
        m_vertexLayout = deviceLayout->m_layout;
        m_vertexLayout->AddRef();

# pipeline layouts aren't relevant
VkPipelineLayout
	VkPipelineLayoutCreateInfo pipelineLayoutInfo = {};
	pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	pipelineLayoutInfo.setLayoutCount = (uint32_t)setLayouts.size();
	pipelineLayoutInfo.pSetLayouts = setLayouts.data();
	pipelineLayoutInfo.pushConstantRangeCount = (uint32_t)ranges.size();
	pipelineLayoutInfo.pPushConstantRanges = ranges.data();

k, i /could/ do multi-texturing (eg. normals) at this point
but i think it might be useful to have some debug text

        g_material = MaterialManager::Alloc(materialSetup);
        assert(g_material);

hmm, Text::RenderAll() is called in Present(), this is a bit late
it uses map() too

Mapping Memory without VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT set: mem obj 0x56. The Vulkan spec states: memory must have been created with a memory type that reports VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT (https://www.khronos.org/registry/vulkan/specs/1.1-extensions/html/vkspec.html#VUID-vkMapMemory-memory-00682)
Assertion failed!



vkCmdPipelineBarrier(): Image barrier 0x00000007003FADF0 references image 0x18 of format VK_FORMAT_D24_UNORM_S8_UINT 
	that must have the depth and stencil aspects set, but its aspectMask is 0x1. The Vulkan spec states: If image has a depth/stencil format with both depth and stencil components, then the aspectMask member of subresourceRange must include both VK_IMAGE_ASPECT_DEPTH_BIT and VK_IMAGE_ASPECT_STENCIL_BIT (https://www.khronos.org/registry/vulkan/specs/1.1-extensions/html/vkspec.html#VUID-VkImageMemoryBarrier-image-01207)


Invalid usage flag for Buffer 0x85 used by vkCmdBindIndexBuffer(). 
	In this case, Buffer should have VK_BUFFER_USAGE_INDEX_BUFFER_BIT set during creation. 
	The Vulkan spec states: buffer must have been created with the VK_BUFFER_USAGE_INDEX_BUFFER_BIT flag (https://www.khronos.org/registry/vulkan/specs/1.1-extensions/html/vkspec.html#VUID-vkCmdBindIndexBuffer-buffer-00433)

###

Vertex attribute at location 8 not consumed by vertex shader
^^ will have to resolve later. happens for Text


Descriptor set 0x5e bound as set #1 encountered the following validation error at vkCmdDrawIndexed() time: Descriptor in binding #1 at global descriptor index 2 is being used in draw but has not been updated.

>	render.exe!VulkanMaterial::VulkanMaterial(const MaterialSetup & setup) Line 24	C++
 	render.exe!Device::CreateMaterial(const MaterialSetup & setup) Line 89	C++
 	render.exe!MaterialManager::InternalAlloc(const MaterialSetup & setup) Line 50	C++
 	render.exe!MaterialManager::Alloc(const MaterialSetup & setup) Line 15	C++
 	render.exe!AssImpLoadMaterial(aiMaterial * data, const std::basic_string<char,std::char_traits<char>,std::allocator<char> > & name, const ResourceParams & params) Line 355	C++
 	render.exe!RecursiveImport(const char * filename, const ResourceParams & params, const aiScene * srcScene, const aiNode * srcNode, SceneObject * dstParent) Line 65	C++
 	render.exe!RecursiveImport(const char * filename, const ResourceParams & params, const aiScene * srcScene, const aiNode * srcNode, SceneObject * dstParent) Line 103	C++
 	render.exe!AssImpLoadScene(const char * filename, const ResourceParams & params, SceneObject * attachObject) Line 154	C++
 	render.exe!Resources::Load(const char * filename, const ResourceParams & params) Line 120	C++
 	render.exe!Scene::Import(const char * filename, const ResourceParams & params) Line 110	C++
 	render.exe!wWinMain(HINSTANCE__ * hInstance, HINSTANCE__ * hPrevInstance, wchar_t * lpCmdLine, int nCmdShow) Line 412	C++
 	[External Code]	
5e is the first descriptor assimp creates
materialSetup
	has vertUniformBytes and fragUniformBytes (apparently)
	vertTextures[] empty
	fragTextures[].size = 1
if i remove the texture reference, the error goes away
yet it its
layout(set = 1, binding = 1) uniform sampler2D diffuseSampler;

				descriptorWrites.SetImage(
					Device::MaterialDescriptorSetBinding_FragDiffuse + textureSetup.m_uvSource,	# textureSetup.m_uvSource = 0
					slot.m_sampler->m_imageSampler.m_vkSampler, 
					slot.m_texture->m_imageView.vkImageView);

we go around like this
Descriptor set 0x29 bound as set #1 encountered the following validation error at vkCmdDrawIndexed() time: Descriptor in binding #1 at global descriptor index 2 is being used in draw but has not been updated.
Descriptor set 0x2a bound as set #1 encountered the following validation error at vkCmdDrawIndexed() time: Descriptor in binding #1 at global descriptor index 2 is being used in draw but has not been updated.
Descriptor set 0x2b bound as set #1 encountered the following validation error at vkCmdDrawIndexed() time: Descriptor in binding #1 at global descriptor index 2 is being used in draw but has not been updated.

if i instead butcher like this
				descriptorWrites.SetImage(
					Device::MaterialDescriptorSetBinding_FragDiffuse + 1 + textureSetup.m_uvSource,
					slot.m_sampler->m_imageSampler.m_vkSampler, 
					slot.m_texture->m_imageView.vkImageView);
ie. add "+ 1"
i instead get
	vkUpdateDescriptorSets() failed write update validation for Descriptor Set 0x29 with error: DescriptorSet 0000000000000029 does not have binding 2. The Vulkan spec states: dstBinding must be less than or equal to the maximum value of binding of all VkDescriptorSetLayoutBinding structures specified when dstSet's descriptor set layout was created (https://www.khronos.org/registry/vulkan/specs/1.1-extensions/html/vkspec.html#VUID-VkWriteDescriptorSet-dstBinding-00315)

if i change it to sample from binding 0; i get no error but it's clearly black

Descriptor set 0x2b bound as set #1 encountered the following validation error at vkCmdDrawIndexed() time: Descriptor in binding #1 at global descriptor index 2 is being used in draw but has not been updated.
set 1 is the vkMaterialDescriptorSet
binding 1 i would have though is the texture, ie Device::MaterialDescriptorSetBinding_FragDiffuse = MaterialDescriptorSetBinding_FragDiffuse (1)

ok, this is the fix
		bindings.AddSamplerLayouts(MaterialDescriptorSetBinding_FragDiffuse, /*MaxMaterialSamplers_Frag*/1, VK_SHADER_STAGE_FRAGMENT_BIT);
so i'm using a fixed DescriptorSetLayout (m_materialDescriptorSetLayout), and the diffuse layout i'm adding has a descriptor count of 2 but i only set 1, we get a moan
but tbh, why do i want more than one descriptor for a single binding index


fix some errors, Text wip

- shader.frag: remove reference to second texture
- shader.vert: remove MODEL_MATRIX_IN_PUSH_CONSTANTS
- Text.cpp: start sorting out material/state usage
- Device_DX11.cpp: comment
- Buffer: add m_size, we need this to update the buffer later
- Image: fix so TransitionImageLayout() can update depthstencils
- Device_Vulkan.cpp: 
  - stub m_stagingBuffer
  - fix so TransitionImageLayout() can update depthstencils
  - fix descriptor setup
  - remove m_tempMaterial <<<
  - move Map/Unmap(VertexBuffer*) out
- Device_VulkanBuffer: 
  - fix accidental hardcoded Usage
  - add skeletal Map() implementation
  - stub some Text calls

###

Text: 
- (startup error) declares colour semantic, but then doesn't use it in the vertex shader
- dtor: Invalidating a command buffer that's currently being recorded: 0x21c87182fc8.
x should be rendered without some xform
x Map/Unmap() are working, but noisy
x only half the text is visible, i think this is why i have set cullmode
  x fixed cull mode
  x fixed tri order
x text isn't updating for some reason. map() only working once?
  - should i have 3 vertex buffers? one per swapChainIndex?
  - maybe creating vertex buffers on the fly is bad?
    it does sounds kinda bad

NO_WORLD_VIEW_PROJECTION_TRANSFORM
- dynamic shader compilation?
- just clear a matric?

###

glslang
	C:\VulkanSDK\1.1.85.0\glslang\README.md
		Instead of building manually, you can also download the binaries for your
		platform directly from the [master-tot release][master-tot-release] on GitHub.
		Those binaries are automatically uploaded by the buildbots after successful
		testing and they always reflect the current top of the tree of the master
		branch.
	https://github.com/KhronosGroup/glslang/releases
		has the actual built releases they refer to
		https://github.com/KhronosGroup/glslang/releases/download/master-tot/glslang-master-windows-x64-Release.zip
		
1>glslang.lib(ShaderLang.obj) : error LNK2038: mismatch detected for '_ITERATOR_DEBUG_LEVEL': value '0' doesn't match value '2' in VertexLayoutSetup.obj
1>glslang.lib(ShaderLang.obj) : error LNK2038: mismatch detected for '	': value 'MD_DynamicRelease' doesn't match value 'MDd_DynamicDebug' in VertexLayoutSetup.obj

my debug has: Multi-threaded Debug DLL (/MDd)		


SPIRV_TOOLS_EXTRA_DEFINITIONS=/D_ITERATOR_DEBUG_LEVEL=0 # something like this mentioned in spirv-tools/README.md
cmake $SOURCE_DIR -DCMAKE_INSTALL_PREFIX="$(pwd)/install" -G "Visual Studio 14 2015 Win64" -DCMAKE_C_FLAGS_DEBUG:INTERNAL="/MDd" -D_ITERATOR_DEBUG_LEVEL=2


cmake --build . --config Debug --target install

ngg, wut there's a build.md which looks simpler
	To build glslang, do the following from a PowerShell command prompt:
	```
	PS > cd C:\VulkanSDK\<version>\glslang
	PS > mkdir build
	PS > cd build
	PS > cmake -G "Visual Studio 12 Win64" ..		# changed to 14
	```

    void setEntryPoint(const char* entryPoint);

            case 'D':
                if (argv[0][2] == 0)
                    Options |= EOptionReadHlsl;
                else
                    UserPreamble.addDef(getStringOperand("-D<macro> macro name"));
                break;
->
    // #define...
    void addDef(std::string def)
    {
        text.append("#define ");
        fixLine(def);

        Processes.push_back("D");
        Processes.back().append(def);

        // The first "=" needs to turn into a space
        const size_t equal = def.find_first_of("=");
        if (equal != def.npos)
            def[equal] = ' ';

        text.append(def);
        text.append("\n");
    }

            if (UserPreamble.isSet())
            shader->setPreamble(UserPreamble.get());

        1234567890123456
line = "#define FOO BAR\n"

###

k, back to test
- view and proj clearly have data in
- pc is identity

shader is still doing xform, so i must have forgotten to change that :P
- ah, text may actually be upside down and back to font (ie. last row/col of matrix wrong)

###

Vertex attribute at location 8 not consumed by vertex shader
Assertion failed!



Invalidating a command buffer that's currently being recorded: 0x1ccc6943df8.

	m_swapChain->NextFrame();
	m_currCommandBuffer = nullptr;

seems to happen because i haven't called Present()
but if i do call Present() then Submit() returns
	result = VK_ERROR_OUT_OF_DATE_KHR (-1000001004)
	and tries to RecreateSwapChain
	which calls vkGetPhysicalDeviceSurfaceCapabilitiesKHR()
	which returned
	 		result	VK_ERROR_SURFACE_LOST_KHR (-1000000000)	VkResult

###

OBJ ERROR : For device 0x179f221b180, DeviceMemory object 0x51 has not been destroyed. The Vulkan spec states: All child objects created on device must have been destroyed prior to destroying device (https://www.khronos.org/registry/vulkan/specs/1.1-extensions/html/vkspec.html#VUID-vkDestroyDevice-device-00378)
LEAK! see previous line for resource, see below for callstack
  @00007ffcd9cde596 ???
  @00007ffcd9ce0293 ???
  @00007ffcd9c7604d ???
  @00007ffcd9c91c1d ???
  @00007ffccf0bda8a ???
  @00007ffcc71da768 ???
  @00007ff77ec040e0 LogicalDevice::Alloc (c:\src\render\src\sdk\vulkan\abstractions\logicaldevice.cpp#113)
  @00007ff77ebc13b0 Buffer::InitBase (c:\src\render\src\sdk\vulkan\abstractions\buffer.cpp#57)
  @00007ff77ebc1250 Buffer::Init (c:\src\render\src\sdk\vulkan\abstractions\buffer.cpp#19)
  @00007ff77ec42c90 VulkanMaterial::VulkanMaterial (c:\src\render\src\sdk\vulkan\device_vulkanmaterial.cpp#34)
  @00007ff77ec44500 Device::CreateMaterial (c:\src\render\src\sdk\vulkan\device_vulkanmaterial.cpp#89)
  @00007ff77eb8a450 MaterialManager::InternalAlloc (c:\src\render\src\material\materialmanager.cpp#50)
  @00007ff77eb12a20 MaterialManager::Alloc (c:\src\render\src\material\materialmanager.h#15)
  @00007ff77eb51c10 AssImpLoadMaterial (c:\src\render\src\loader\assimp\assimpmaterialloader.cpp#355)
  @00007ff77eb5e8c0 RecursiveImport (c:\src\render\src\loader\assimp\assimpsceneloader.cpp#65)
  @00007ff77eb5e8c0 RecursiveImport (c:\src\render\src\loader\assimp\assimpsceneloader.cpp#103)
  @00007ff77eb5e240 AssImpLoadScene (c:\src\render\src\loader\assimp\assimpsceneloader.cpp#154)
  @00007ff77eba9260 Resources::Load (c:\src\render\src\resources\resources.cpp#120)
  @00007ff77ebbce80 Scene::Import (c:\src\render\src\scene\scene.cpp#110)
  @00007ff77eb9d830 wWinMain (c:\src\render\src\render.cpp#412)
  @00007ff77ec8e910 invoke_main (f:\dd\vctools\crt\vcstartup\src\startup\exe_common.inl#118)
  @00007ff77ec8e6c0 __scrt_common_main_seh (f:\dd\vctools\crt\vcstartup\src\startup\exe_common.inl#253)
  @00007ff77ec8e6a0 __scrt_common_main (f:\dd\vctools\crt\vcstartup\src\startup\exe_common.inl#296)
  @00007ff77ec8e950 wWinMainCRTStartup (f:\dd\vctools\crt\vcstartup\src\startup\exe_wwinmain.cpp#17)
  @00007ffd274a3020 BaseThreadInitThunk
  @00007ffd296f1440 RtlUserThreadStart

  	VulkanMaterial(const MaterialSetup& setup)
			if (setup.m_numFragUniformBytes)
			{
				// TODO: possibly we should make this handle null and init to 0
				m_fragUniformBuffer.Init(logicalDevice, device->m_tempCommandBuffer, setup.m_fragUniformBytes, setup.m_numFragUniformBytes, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);

				descriptorWrites.SetUniformBuffer(Device::MaterialDescriptorSetBinding_FragMaterialUniforms, m_fragUniformBuffer.vkBuffer, 0, setup.m_numFragUniformBytes);
			}

###

https://www.khronos.org/assets/uploads/developers/library/2018-gdc-webgl-and-gltf/2-Vulkan-HLSL-There-and-Back-Again_Mar18.pdf
	Two SPIR-V extensions
	- SPV_GOOGLE_decorate_string
	- OpDecorateStringGOOGLE - decorates variable with string
	- OpMemberDecorateStringGOOGLE - decorate struct member with string
	- SPV_GOOGLE_hlsl_functionality1
	- HlslCounterBufferGOOGLE - link a counter buffer to a UAV resource that has an
	associated counter
	- HlslSemanticGOOGLE - decorate an input or output variable id with a string 		<<<
	  representing semantic as defined in the HLSL source
	  # next page shows practicle example of this, we can kinda see position tie up (though indices are weird)
	  # i'm less even clear how the buffers are working
yeah, they also advocate data is read by reflection (SPIRV-Reflect)	  
you can get the offsets out! i guess Ali isn't yet
yeah, they're visible on hte next page

ok, my cbuffers i markup like this
	cbuffer cbPerFrame : register(b0)
	{
	    // unused
	};
then i refer to them in code by enum
    enum VertexConstantBufferID
    {
        VertexConstantBufferID_PerFrame,            // 0
        VertexConstantBufferID_PerObjectGeneric,    // 1
        VertexConstantBufferID_PerObjectMaterial,   // 2
        VertexConstantBufferID_PerObjectBones,      // 3
        VertexConstantBufferID_PostProcess,         // 4
        VertexConstantBufferID_Reflection,          // 5
    };
and call SetVertexConstantBuffer()
so if i can get it to mark these up, at least with the cb index
though tbh: the shader only has a cbid
yet in code, i'll have (binding, set)

i'm /guessing/ from the code there that they are just counting up the bindings
and since you can reflect the name, 
then resolve the name into a (set, binding) in code
you get the mapping done for you

mostly i think i'd be happy with
- try starting to use hlsl and see what's viable
- maybe initially use markup on the attributes, with reflection later
- markup the constant buffers (likely tbh they change anyway, kinda depends how push constants fit in)

https://antiagainst.github.io/post/hlsl-for-vulkan-resources/

decorate
	https://antiagainst.github.io/post/hlsl-for-vulkan-semantic-strings-and-location-numbers/
	hlsl_functionality1: Decorate

hlsl mapping to vulkan
	https://antiagainst.github.io/post/shader-toolchain-hlsl-in-vulkan/
	https://github.com/Microsoft/DirectXShaderCompiler/blob/master/docs/SPIR-V.rst#hlsl-types

-D enables hlsl parsing
- doesn't like out
- or location
- or layout(push_constant)


typedef enum {
    EShSourceNone,
    EShSourceGlsl,
    EShSourceHlsl,
} EShSource;                  // if EShLanguage were EShStage, this could be EShLanguage instead

struct TInputLanguage {
    EShSource languageFamily; // redundant information with other input, this one overrides when not EShSourceNone
    EShLanguage stage;        // redundant information with other input, this one overrides when not EShSourceNone
    EShClient dialect;
    int dialectVersion;       // version of client's language definition, not the client (when not EShClientNone)
};

    void setEnvInput(EShSource lang, EShLanguage envStage, EShClient client, int version)
    {
        environment.input.languageFamily = lang;
        environment.input.stage = envStage;
        environment.input.dialect = client;
        environment.input.dialectVersion = version;
    }


    if (Options & EOptionReadHlsl)
        messages = (EShMessages)(messages | EShMsgReadHlsl);

    if ((Options & EOptionReadHlsl) && !((Options & EOptionOutputPreprocessed) || (Options & EOptionSpv)))
        Error("ERROR: HLSL requires SPIR-V code generation (or preprocessing only)");


    if (Options & EOptionSpv)
        messages = (EShMessages)(messages | EShMsgSpvRules);		# EOptionSpv (set by setVulkanSpv and setOpenGlSpv )
    if (Options & EOptionVulkanRules)
        messages = (EShMessages)(messages | EShMsgVulkanRules);		# EOptionVulkanRules (set by setVulkanSpv and setOpenGlSpv )
setVulkanSpv() called if 
- target-env is vulkan 1.0 or 1.0
- -H
- -V set (ours is!)

okay, EShMsgReadHlsl was the key
we've built some shaders
idk if they will work on android etc atm


OBJ[0x1a] : CREATE ShaderModule object 0x15
OBJ[0x1b] : CREATE ShaderModule object 0x16
No entrypoint found named `main` for stage VK_SHADER_STAGE_VERTEX_BIT.. 
	The Vulkan spec states: pName must be the name of an OpEntryPoint in module with an execution model that matches stage 
	(https://www.khronos.org/registry/vulkan/specs/1.1-extensions/html/vkspec.html#VUID-VkPipelineShaderStageCreateInfo-pName-00707)
Assertion failed!

Program: C:\src\render\x64\VulkanDebug\render.exe
File: c:\src\render\src\sdk\vulkan\abstractions\instance.cpp
Line: 200

Expression: false

For information on how your program can cause an assertion
failure, see the Visual C++ documentation on asserts

so in shader.vert.hlsl i have
	gl_PerVertex main(VSInput input)
and when i create the shader i specify
		VkPipelineShaderStageCreateInfo vertShaderStageInfo = {};
		vertShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		vertShaderStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
		vertShaderStageInfo.module = vertShaderModule;
		vertShaderStageInfo.pName = "main";

https://www.khronos.org/assets/uploads/developers/library/2018-gdc-webgl-and-gltf/2-Vulkan-HLSL-There-and-Back-Again_Mar18.pdf
	shows spirv-dis
that's part of vulkan sdk
	c:\VulkanSDK\1.1.85.0\bin\spirv-dis.exe C:\src\render\data\shaders\vulkan-vert.spv

               OpEntryPoint Vertex 
               		%main "main" 
               		%input_position %input_inColor %input_texCoord 
               		%_entryPointOutput_gl_Position %_entryPointOutput_fragColor %_entryPointOutput_fragTexCoord

               OpSource HLSL 500
               OpName %main "main"

               OpName %input_position "input.position"
               OpName %input_inColor "input.inColor"
               OpName %input_texCoord "input.texCoord"
               OpName %_entryPointOutput_gl_Position "@entryPointOutput.gl_Position"
               OpName %_entryPointOutput_fragColor "@entryPointOutput.fragColor"
               OpName %_entryPointOutput_fragTexCoord "@entryPointOutput.fragTexCoord"

               OpDecorate %input_position Location 0
               OpDecorate %input_inColor Location 8
               OpDecorate %input_texCoord Location 12
               OpDecorate %_entryPointOutput_gl_Position Location 0			## bit mad
               OpDecorate %_entryPointOutput_fragColor Location 0
               OpDecorate %_entryPointOutput_fragTexCoord Location 1

ok, i guess lets first see if i can create a pipeline with the spv i produced externally..
nope :P
	Vertex shader consumes input at location 8 but not provided
	Assertion failed!
k, i forgot to ifdef it
next problem
	Vertex attribute at location 8 not consumed by vertex shader
	Assertion failed!
hmm, ok, well it ran, but it's black :P
renderdoc: looks weird that position and fragColor are location 0, so removed fragColor

ok, lets compare shaders then :P


vert
	bad (curr)
		#version 450

		layout(set = 0, binding = 0, std140) uniform ubo
		{
		    layout(row_major) mat4 view;
		    layout(row_major) mat4 proj;
		} _32;

		layout(push_constant, std430) uniform pc
		{
		    layout(row_major) mat4 model;
		} _22;

		layout(location = 0) in vec3 input_position;
		layout(location = 12) in vec2 input_texCoord;
		layout(location = 0) out vec4 _entryPointOutput_gl_Position;
		layout(location = 1) out vec2 _entryPointOutput_fragTexCoord;

		void main()
		{
		    _entryPointOutput_gl_Position = ((_32.proj * _32.view) * _22.model) * vec4(input_position, 1.0);
		    _entryPointOutput_fragTexCoord = input_texCoord;
		}
	good (old)
		#version 450

		layout(set = 0, binding = 0, std140) uniform UniformBufferObject
		{
		    mat4 view;
		    mat4 proj;
		} ubo;

		layout(push_constant, std430) uniform pushConstants
		{
		    mat4 model;
		} pc;

		layout(location = 0) in vec3 inPosition;
		layout(location = 0) out vec4 fragColor;
		layout(location = 1) out vec2 fragTexCoord;
		layout(location = 12) in vec2 inTexCoord;

		void main()
		{
		    mat4 model = pc.model;
		    gl_Position = ((ubo.proj * ubo.view) * model) * vec4(inPosition, 1.0);
		    fragColor = vec4(1.0);
		    fragTexCoord = inTexCoord;
		}
	most obvious difference is row_major
	forcing in column_major, it still seems to ignore it
frag
	bad (curr)
		#version 450

		layout(set = 1, binding = 1) uniform texture2D diffuseTexture;
		layout(set = 1, binding = 1) uniform sampler diffuseSampler;

		layout(location = 0) in vec4 input_gl_Position;
		layout(location = 1) in vec2 input_fragTexCoord;
		layout(location = 0) out vec4 _entryPointOutput_outColor;

		void main()
		{
		    _entryPointOutput_outColor = texture(sampler2D(diffuseTexture, diffuseSampler), input_fragTexCoord);
		}
	good (old)
		#version 450

		layout(set = 1, binding = 1) uniform sampler2D diffuseSampler;

		layout(location = 0) out vec4 outColor;
		layout(location = 0) in vec4 fragColor;
		layout(location = 1) in vec2 fragTexCoord;

		void main()
		{
		    outColor = fragColor * texture(diffuseSampler, fragTexCoord);
		}

ok, it's loading the spv files, but nothing on screen
ah yeah, i thought it might be a column major problem

Applying row_major or column_major attributes to a stand-alone matrix will be ignored by the compiler because RowMajor and ColMajor 
decorations in SPIR-V are only allowed to be applied to members of structures. A warning will be issued by the compiler.
^ mine is a structure
^ but i'm using column_major not ColMajor 

	output.gl_Position = transpose(proj) * transpose(view) * model * float4(input.position, 1.0);
looks ok in vs out

vp
layout(location = 0) in vec3 input_position;
layout(location = 12) in vec2 input_texCoord;
layout(location = 0) out vec4 _entryPointOutput_gl_Position;
layout(location = 1) out vec2 _entryPointOutput_fragTexCoord;

fp
layout(location = 0) in vec4 input_gl_Position;
layout(location = 1) in vec2 input_fragTexCoord;
layout(location = 0) out vec4 _entryPointOutput_outColor;


ah, ok, in good
output signiture is
									index 	reg 	type 	sysvalue 	mask 	used
- gl_PerVertex.input_gl_Position			-		float4	Position 	rgba 	rgba
- fragColor 								0		float4 	Undefined	rgba 	rgba
- fragTexCoord 								1		float2 	Undefined 	rg 		rg

in bad, we jsut output to reg 0, SysValue undefined

ok, slapping ": SV_POSITION" on the end seems enough

ok, can mostly resurrect except
- NO_WORLD_VIEW_PROJECTION_TRANSFORM doesn't work, because we can't build shaders dynamically
- we have to transpose() everything because 'column_major' is ignored
  ^ ok, other way around. if we explicitly specify 'row_major' then it works as i'd expect

so lets enable DYNAMIC_COMPILATION
once again fails with
No entrypoint found named `main` for stage VK_SHADER_STAGE_VERTEX_BIT.. The Vulkan spec states: pName must be the name of an OpEntryPoint in module with an execution model that matches stage (https://www.khronos.org/registry/vulkan/specs/1.1-extensions/html/vkspec.html#VUID-VkPipelineShaderStageCreateInfo-pName-00707)
Assertion failed!

made code.disasm vs data.disasm
code.disasm is practically empty
certainly, there is no main in there, so fair enough!

the shader text goes in ok
PreprocessedCStr even looks to have main in it
however, it's only producing 127*4 = 628 bytes

    void setEntryPoint(const char* entryPoint);

switch to hlsl with vulkan markup

- note: matrices need explicit row_major markup currently
- GLSLangCompiler now needs to explicitly take vert/frag,
  it can't be decuded from extension
- force EntryPoint or no code is generated :P
- tbh is dxc a better compiler? idk

probably best to do some more work on Material now
+		[0]	{location=0 binding=0 format=VK_FORMAT_R32G32B32_SFLOAT (106) ...}	VkVertexInputAttributeDescription
+		[1]	{location=12 binding=0 format=VK_FORMAT_R32G32_SFLOAT (103) ...}	VkVertexInputAttributeDescription
+		[2]	{location=1 binding=0 format=VK_FORMAT_R32G32B32_SFLOAT (106) ...}	VkVertexInputAttributeDescription
+		[3]	{location=2 binding=0 format=VK_FORMAT_R32G32B32_SFLOAT (106) ...}	VkVertexInputAttributeDescription
+		[4]	{location=3 binding=0 format=VK_FORMAT_R32G32B32_SFLOAT (106) ...}	VkVertexInputAttributeDescription

layoutSetup	{m_elements={ size=5 } }	VertexLayoutSetup
+		[0]	{m_semantic=Semantic_Position (0) m_semanticIndex=0 m_format=Format_Float3 (1) }	VertexLayoutSetup::Element
+		[1]	{m_semantic=Semantic_TexCoord (1) m_semanticIndex=0 m_format=Format_Float2 (0) }	VertexLayoutSetup::Element
+		[2]	{m_semantic=Semantic_Normal (2) m_semanticIndex=0 m_format=Format_Float3 (1) }	VertexLayoutSetup::Element
+		[3]	{m_semantic=Semantic_BiNormal (3) m_semanticIndex=0 m_format=Format_Float3 (1) }	VertexLayoutSetup::Element
+		[4]	{m_semantic=Semantic_Tangent (4) m_semanticIndex=0 m_format=Format_Float3 (1) }	VertexLayoutSetup::Element

vertexSetup.m_defines
+		[0]	{name="DIFFUSE_TEXTURE" definition="1" }	ShaderDefine
+		[1]	{name="DIFFUSE_TEXTURE_TEXCOORD" definition="Input.vTexCoord0" }	ShaderDefine
+		[2]	{name="HAS_UV_CHANNEL_0" definition="1" }	ShaderDefine
+		[3]	{name="LIGHTING" definition="1" }	ShaderDefine
+		[4]	{name="DIFFUSE_LIGHTING" definition="1" }	ShaderDefine
+		[5]	{name="SPECULAR_LIGHTING" definition="1" }	ShaderDefine
+		[6]	{name="HAS_TANGENTS_AND_BINORMALS" definition="1" }	ShaderDefine
+		[7]	{name="DIFFUSE_COLOUR" definition="1" }	ShaderDefine
[aside: SM shouldn't be part of vertexSetup]

vertex shader writes to output location 3.0 which is not consumed by fragment shader


    #ifdef LIGHTING
    colour.rgb = ApplyLighting(
        Input.vPositionView,
        Input.vNormal,
        colour.rgb, // diffuse
        specColour,
        g_vMatSpecularShininess);
    #endif
->
float3 ApplyLighting(
    float3 vPositionView,
    float3 vNormalView,
    float3 vDiffuseColour,
    float3 vSpecularColour,
    float  fSpecularPower )
{
    // pack data up into a struct so the code looks cleaner
    // in practice the optimiser is insanely good at removing all this)
    PixelData pix;
    pix.vPositionView = vPositionView;
    pix.vNormalView = vNormalView;						<<
    pix.vDiffuseColour = GammaToLinear(vDiffuseColour);	<<
    pix.vSpecularColour = vSpecularColour;
    pix.fSpecularPower = fSpecularPower;

    float3 colour = float3(0, 0, 0);
    
    #if defined(AMBIENT_LIGHTING)
    colour += pix.vDiffuseColour * g_vAmbient;
    #endif

    #if   defined(APPLY_LIGHT_DIR_0)
    colour += ApplyDirLight(pix, g_lights[0]);
    #elif defined(APPLY_LIGHT_POS_0)
    colour += ApplyPosLight(pix, g_lights[0]);
    #endif
->
float3 ApplyDirLight(
    PixelData pix,
    LightData light)
{
    return ApplyLightHelper(pix, light.m_vLightPosDir, light.m_vLightColour);
}
->
float3 ApplyLightHelper(
    PixelData pix,
    float3 vLightDirView,
    float3 vLightColour)
{
    float3 vColour = pix.vDiffuseColour;

    #ifdef DIFFUSE_LIGHTING
    float fDiffuse = saturate(dot(vLightDirView, pix.vNormalView));		<<<
    vColour *= fDiffuse;
    #endif

    #if defined(SPECULAR_LIGHTING) && 1
    if (fDiffuse > 0) // needed? (yup, otherwise we specular light the backface - only really an issue for two-sided stuff)
    {
        // additional ref, per http://stackoverflow.com/questions/26639402/specular-reflection-in-hlsl

        float3 vertexToEye = normalize(-pix.vPositionView);

        #ifdef CHEAP_BLINN_PHONG // Blinn–Phong
        float3 L = vLightDirView; // nb. not negated. so presumably my light vector is wrong
        float3 halfVector = normalize(L + vertexToEye);
        float fSpecular = saturate(dot(pix.vNormalView, halfVector));
        #else // full Phong (reflect() is expensive)
        float3 lightReflect = normalize(reflect(-vLightDirView, pix.vNormalView));
        float fSpecular = saturate(dot(vertexToEye, lightReflect));
        #endif

        fSpecular = pow(fSpecular, pix.fSpecularPower);

        vColour += (pix.vSpecularColour * fSpecular);
    }
    #endif

    return vColour * vLightColour;
}

Device holds m_uniformBuffers[]
- created in InitUniformBuffers()
- assigned in InitDescriptorSets()
i must have UBs in material, so can't i reuse that (hopefully an array?)
- VulkanMaterial makes a single 'Buffer m_fragUniformBuffer;'


vkUpdateDescriptorSets(): pDescriptorWrites[0].pBufferInfo[0].offset (0xdddddddddddddddd) must be a multiple of device limit minUniformBufferOffsetAlignment 0x100. The Vulkan spec states: If descriptorType is VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER or VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, the offset member of each element of pBufferInfo must be a multiple of VkPhysicalDeviceLimits::minUniformBufferOffsetAlignment (https://www.khronos.org/registry/vulkan/specs/1.1-extensions/html/vkspec.html#VUID-VkWriteDescriptorSet-descriptorType-00327)
Assertion failed!

ok, so this
		for (size_t i = 0; i < numSwapImages; i++)
		{
			DescriptorSet::DescriptorWrites descriptorWrites(m_globalDescriptorSet.m_descriptorSets[i]);
			descriptorWrites.SetUniformBuffer(GlobalDescriptorSetBinding_VertGlobalUniforms, m_vertGlobalUniforms[i].vkBuffer, 0, sizeof(VertGlobalUniforms));
            descriptorWrites.SetUniformBuffer(GlobalDescriptorSetBinding_LightingUniforms, m_lightingUniforms[i].vkBuffer, 0, sizeof(LightingPixelConstantBuffer));

			m_globalDescriptorSet.Write(vkLogicalDevice, descriptorWrites);
		}
->
		void SetUniformBuffer(int bindingIndex, VkBuffer vkBuffer, int offset, size_t size)
			# create a VkDescriptorBufferInfo and add it to m_buffers
			# now add m_buffers.back() to m_writes
			# *however* m_buffers is a vector<>, so the moment it resizes we fail
			# so either we resize() the vectors in advance, or we store pointers


vertex shader writes to output location 3.0 which is not consumed by fragment shader
Assertion failed!

ok, so we now need to set (i think, just)
    float3 vLightDirView = g_lights[0].m_vLightPosDir;

    void SetGlobalLights(const DirectX::XMFLOAT3& ambient, const Light* lights, const size_t numLights, const LightingConfig* lightingConfig = NULL, const bool setScissorRect = false);
    void SetDeferredLights(const Light* lights, const size_t numLights); // confusing this is Light* while other is Light** ?


struct VertGlobalUniforms
{
	glm::mat4 view;		// 4*4*4=64
	glm::mat4 proj;
}; // so size IS 128

    struct LightData // 32 bytes
    {
        DirectX::XMFLOAT3   m_lightPosDir;
        float               m_lightInvRadiusSquare;

        DirectX::XMFLOAT3   m_lightColour;
        float               m_padding;
    };

    static const unsigned int MaxLights = 4;
    struct LightingPixelConstantBuffer // 32 bytes + (4 * 32) = 160 bytes. so wtf is writing 88 bytes!!?!
    {
        DirectX::XMFLOAT2   m_depthPlanes;
        DirectX::XMFLOAT2   m_specPowerRange;

        DirectX::XMFLOAT3   m_ambient;
        float               m_padding1;

        LightData           m_lights[MaxLights];
    };

void Device::SetGlobalLights(const DirectX::XMFLOAT3& ambient, const Light* lights, const size_t numLights, const LightingConfig* lightingConfig, const bool setScissorRect)
	LightingPixelConstantBuffer cb; # 160 bytes
...
    VkDevice vkLogicalDevice = m_logicalDevice->GetDevice();
    Buffer& uniformBuffer = m_lightingUniforms[m_acquiredImageIndex];
    void* data = uniformBuffer.Map(vkLogicalDevice, 0, sizeof(cb));
    memcpy(data, &cb, sizeof(cb));
    uniformBuffer.Unmap(vkLogicalDevice);

renderdoc says when the buffer was created it was 88 bytes
yet
            VkDeviceSize bufferSize = sizeof(LightingPixelConstantBuffer); // TODO: not a great name for vulkan :P
            m_lightingUniforms[i].InitBase(
                m_logicalDevice,
                bufferSize,
                VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
i'm going to guess that the materials buffer is 88 bytes and somehow sets have got muddled
yup
		sizeof(GenericMaterialPixelConstantBufferData)	88	unsigned __int64

gah, it even says its in set 1 in the UB setup >_<
// binding,set
[[vk::binding(0, 1)]] cbuffer cbLighting : register(b3)
^^ so i've got the indices the wrong way around

so, our g_lights[0].m_vLightPos
	0.40825
	0.8165
	-0.40825

in SetGlobalLights()
	srcLight
+		m_vector	{x=0.500000000 y=1.00000000 z=-0.500000000 }	DirectX::XMFLOAT3
+		m_colour	{x=1.00000000 y=1.00000000 z=1.00000000 }	DirectX::XMFLOAT3
normalised light vector
	vec = {m128_f32=0x000000bbe1ffb2b0 {0.408248276, 0.816496551, -0.408248276, 0.000000000} m128_u64=0x000000bbe1ffb2b0 {...} ...}

k, which is exactly what is stored	

vs: the output normal matches the input normal, which is correct - as the camera is unmoved

https://renderdoc.org/vulkan-in-30-minutes.html

###

first lighting, many TODO:s

- hlsl
  - cruft in some lighting sections from original hsls code
  - add some comments about binding and set usage (TODO: potentially we could use defines for these?)
- AssImpMeshLoader
  - can enable normals, but not tangents yet (TODO:)
- fix DescriptorSet::DescriptorWrites() for array resize changing pointers
- Device_Vulkan
  - rename UniformBuffer struct to VertGlobalUniformes
  - rename MaterialDescriptorSetBinding_FragDiffuse to MaterialDescriptorSetBinding_FragDiffuseTexture
  - InitDescriptorSetLayout()
    - add comments to show what we're creating
    - create GlobalDescriptorSetBinding_LightingUniforms too (in the global descriptor, for now)
  - m_uniformBuffers -> m_vertGlobalUniforms
  x add m_lightingUniforms (TODO: code sharing for these)
  x remove some more of m_tempMaterialDescriptorSet (TODO: fully remove)
  - ditto for Device::CreateShaderModule
  x stub Device::SetGlobalLights() (TODO: move to new Lights file?)
x VulkanMaterial: add note (TODO: uniform buffer needs to be tripple buffered and share code with other uniform buffers)
- VulkanPipeline housekeeping
- VulkanPrivate.h: add a note about maybe reflecting structures to headers
- render.cpp: switch to a simple light to test lighting

todo
- split lighting out into its own UniformBuffer?
  or possibly PushConstants? (nah, it's 160 bytes)

        ShaderDefineVector defines(shaderCodeSetup.GetDefines());
        defines.push_back(ShaderDefine("VULKAN", "1"));

        const char* definesString = ShaderDefineVectorToString(defines);

APPLY_LIGHT_ not being defined any more
this was being done in Device::Compile() which isn't being used any more
tbh could resurrect it


use Lighting.hlsl for lighting!

- Lighting.hlsl: add binding (note: seemed to need to be on same ling as cbuffer decl)
- shader.frag.hlsl: 
  - remove (now duplicated) lighting structs
  - use proper ApplyLighting()
- Text.cpp, AssImpMeshLoader.cpp, Device_Vulkan.cpp
  - CreatePipelineState() takes ShaderCode*
- Device_VulkanPipeline.cpp, VulkanShaderCode.h
  - create a ShaderCode abstraction rather than trying to shim it in the Pipeline code
  - THE IMPORTANT BIT: Device::Compile() can now add the lighting defines to the shader

for spec we need
- a model with SPECULAR_LIGHTING << current one has it
- [v->p] Input.vPositionView
- [from material, or texture ultimately] vSpecularColour, fSpecularPower

specularColour = {r=0.0250980388 g=0.0250980388 b=0.0250980388 }

fragData.m_matDiffuseColour = {x=0.690196097 y=0.690196097 z=0.690196097 ...}
fragData.m_matSpecularColourShininess = {x=1.25490189 y=1.25490189 z=0.0250980388 ...}


inline void Material::UpdateConstantBufferDataFromCache()
{
#ifdef VULKAN
	// VULKAN_TODO: fix this later
#else
    Device* device = Device::Get();

    assert(m_pixelConstantBufferCache.m_matSpecularColourShininess.w >= Device::s_specPowerRangeMin);
    assert(m_pixelConstantBufferCache.m_matSpecularColourShininess.w <= Device::s_specPowerRangeMax);

cbuffer cbPerObjectMaterial : register(b2)
{
    float4  g_vAmbientColour        : packoffset(c0);
    float4  g_vDiffuseColour        : packoffset(c1);

    float3  g_vMatSpecularColour    : packoffset(c2);
    float   g_vMatSpecularShininess : packoffset(c2.w);

    float   g_fReflectivity         : packoffset(c3.x);
    float   g_fDetailPower          : packoffset(c3.y);
    float   g_fDetailRange          : packoffset(c3.z);

    float2  g_vDetailTile0          : packoffset(c4.x);
    float2  g_vDetailTile1          : packoffset(c4.z);
    float2  g_vDetailTile2          : packoffset(c5.x);
};
<-
    // see cbPerObjectMaterial in SimplePixel.hlsl
    struct PixelConstantBufferData
    {
        DirectX::XMFLOAT4       m_matAmbientColour;
        DirectX::XMFLOAT4       m_matDiffuseColour; // tbh, weird to have this in the pixel shader. this is just per the stolen original
        DirectX::XMFLOAT4       m_matSpecularColourShininess; // .rgb = colour, .a = shininess
        float                   m_reflectivity;
        float                   m_detailPower;
        float                   m_detailRange;
        float                   m_pad;
        float                   m_detailTile0[2];
        float                   m_detailTile1[2];
        float                   m_detailTile2[2];
    };
    

fix up dx11 path a bit, works but no lighting

- all the lighting has gone, but it's running again
- rough pipeline and material implementation
  - pipeline
    - p/v constant buffers, filled but not updatable (per vk)
  - material
- strip some vulkan things from the build 
  had to edit vcxproj manually for some reason
- TODO
  x DX11PipelineState needs moving out to own file
  x DX11PipelineState needs a name, and sub-resource names
  - figure out a way to set stencil ref
  - figure out a way to set m_matSpecularColourShininess when dirtied
  - same for m_pixelConstantBufferCache.m_matSpecularColourShininess.w
    and code in Material::SetMaterialSlotData()

ah, i've binned lightingConfig from PipelineState, does that matter?


problem
                    MaterialTextureSetup textureSetup;
                    PopulateTextureSetup(textureSetup, data, texType, t); << we get the texture coordinate index from the aiMaterial inside this function
					...
					materialSetup.SetTexture(textureSetup.m_uvSource, textureSetup); // MAT_TODO: do slots map perfectly here?
the uv source is being used as the material type


all: fixed uvsource/materialid mess

- i'd optimistically hoped they were the same thing
- MaterialTextureSetup now has an m_materialSlotID
- MaterialTextureSetup::SetTexture() uses the textureSetup.m_materialSlotID to compare (not the m_uvSource)
- Material creates & exposes materialSlotID -> uvChannel mapping
- DX11Material now sets textures from m_materialSlotID not m_uvChannel
- Loaders: set m_materialSlotID, fix AddMaterialSlotDefinesIfPresent() to use slot->channel mapping
- fixes for vulkan build
- TODO:
  x probably give MaterialTextureSetup a ctor which takes slot
  - remove m_hasMaterialSlots remnants

###

k, comparing dx11 against original version
- alarmingly similar outside deferred render
- the animated guy crashes in both too

    #ifdef LIGHTING
    colour.rgb = ApplyLighting(
        Input.vPositionView,
        Input.vNormal,
        colour.rgb, // diffuse
        specColour,
        g_vMatSpecularShininess);
    #endif
vPositionView is only passed through if
    #if defined(SPECULAR_LIGHTING) || defined(DEFERRED_LIGHTING) // deferred lighting needs vPositionView.z to write to LinearDepth

setup.m_defines
+		[0]	{name="DIFFUSE_TEXTURE" definition="1" }	ShaderDefine
+		[1]	{name="DIFFUSE_TEXTURE_TEXCOORD" definition="Input.vTexCoord0" }	ShaderDefine
+		[2]	{name="HAS_UV_CHANNEL_0" definition="1" }	ShaderDefine
+		[3]	{name="AMBIENT_LIGHTING" definition="1" }	ShaderDefine
+		[4]	{name="LIGHTING" definition="1" }	ShaderDefine
+		[5]	{name="DIFFUSE_LIGHTING" definition="1" }	ShaderDefine
+		[6]	{name="HAS_TANGENTS_AND_BINORMALS" definition="1" }	ShaderDefine

yeah it's used in the forward rendering path so seems ok
granted you don't actually need it unless you have specular lighting
- ah, except if it's a pos light
- meh, let's pass it through then

remaining dx11 issues
- obviously duck is very dark, same for karen_suit
- kadeblader(sp?) crashes in DrawIndexed()
	D3D11 ERROR: ID3D11DeviceContext::DrawIndexed: 
	The Shader Resource View dimension declared in the shader code (TEXTURECUBE) does not match the view type bound to slot 4 of the Pixel Shader unit (TEXTURE2D).  
	This mismatch is invalid if the shader actually uses the view (e.g. it is not skipped due to shader code branching). 
	[ EXECUTION ERROR #354: DEVICE_DRAW_VIEW_DIMENSION_MISMATCH]
- spec_cube has no lighting
- shaojun is missing (loader removed?)
dark
- tonemap is definitely a part of it

if i change the global light to world space, it's very bright ;)
may have a lighting bug

duck is back to front on vulkan

- AssImpMaterialLoader.cpp
	cullMode = CullMode_Back (0)	# only because isTwoSided was false
	# never copied anywhere: aaah, it's written to materialSetup.m_cullMode

- no culling: bob, ladybird, lara

there are no normals in my stream :P
dx definitely has normals
yeah i do, clicked on the wrong object :P

cull mode:	back
front ccw: 	tick

while on dx: 'front ccw' is unticked

dx11 code
        case CullMode_Back:     desc.CullMode = D3D11_CULL_BACK; break;
        case CullMode_Front:    desc.CullMode = D3D11_CULL_FRONT; break;
        case CullMode_None:     desc.CullMode = D3D11_CULL_NONE; break;
        desc.FrontCounterClockwise = FALSE;
vulkan
            rasterizationState.cullMode = VK_CULL_MODE_BACK_BIT;
            rasterizationState.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; << even the sample code says clockwise. i think i went mad
if i flip that, everything is black until i change the light (at which point everything looks fine)


        clearColour4 = g_clearColour;

orelov
vertex shader writes to output location 3.0 which is not consumed by fragment shader
^ location 3 is binormal
- binormal is used by
  - heightmap
  - if we have a normal texture (i bet we should do)
- ok, i filter tangents in assimp too

my shader needs

        float2 normalUV = NORMAL_TEXTURE_TEXCOORD;

k, i have a horrible claggy graphicspipeline, that does want to go
but it's clinging to a pipelineLayout, which is used by
- Device::SetMaterial()'s m_currCommandBuffer->BindDescriptorSets() call
- Device::CreatePipelineState() which has to pass it to VulkanPipelineState for vkCreateGraphicsPipelines()
- Device::SetObjectRenderData() which uses it to set the push constants
so iirc i was going to have an uber-layout, so lets try that again
^ it should be called m_globalPipelineLayout or something for clarity <<<<<
^ getting confused between pipelinelayout and vertexlayout.


GLSL Parsing Failed for: shaders/shader.frag.hlsl
ERROR: 0:90: 'vTangent' : no such field in structure 
ERROR: 0:90: '' : Could not perform requested binary operation 
ERROR: 0:90: 'assignment expression' : Expected 
(null)(90): error at column 43, HLSL parsing failed.
ERROR: 4 compilation errors.  No code generated.

+		[0]	{name="DIFFUSE_TEXTURE" definition="1" }	ShaderDefine
+		[1]	{name="DIFFUSE_TEXTURE_TEXCOORD" definition="Input.vTexCoord0" }	ShaderDefine
+		[2]	{name="HAS_UV_CHANNEL_0" definition="1" }	ShaderDefine
+		[3]	{name="NORMAL_TEXTURE" definition="1" }	ShaderDefine
+		[4]	{name="NORMAL_TEXTURE_TEXCOORD" definition="Input.vTexCoord0" }	ShaderDefine
+		[5]	{name="HAS_UV_CHANNEL_0" definition="1" }	ShaderDefine
>>		[6]	{name="LIGHTING" definition="1" }	ShaderDefine
+		[7]	{name="AMBIENT_LIGHTING" definition="1" }	ShaderDefine
+		[8]	{name="DIFFUSE_LIGHTING" definition="1" }	ShaderDefine
+		[9]	{name="SPECULAR_LIGHTING" definition="1" }	ShaderDefine
+		[10]	{name="HAS_TANGENTS_AND_BINORMALS" definition="1" }	ShaderDefine
+		[11]	{name="YAY_VULKAN" definition="1" }	ShaderDefine
+		[12]	{name="APPLY_LIGHT_DIR_0" definition="1" }	ShaderDefine

#if defined(HAS_TANGENTS_AND_BINORMALS)
    #define HAS_TANGENTS
    #define HAS_BINORMALS
#endif


lets 'av some normals!

- moved textures to find binding, material information will follow
  x TODO: that's actually a bit stupid, fix in next commit << changed my mind
- shaders modified to consistently use HAS_UV_CHANNEL_x
  and to NORMAL_TEXTURE
  x TODO: we should use DIFFUSE_TEXTURE too
- add normal map sampling
  - TODO: try and remember what NORMAL_TEXTURE_ALREADY_X2BIASED is for
- fix copy/paste error preventing tangents/binormals making it to fragment shader
- [Init/Done]GraphicsPipeline() renamed to InitGlobalPipelineLayout()
  and all the other legacy code in it gutted
- the humble m_pipelineLayout renamed to m_globalPipelineLayout
  so i remember it's actually important. it also gets a glorious comment
- same for QueuePassCommands, totally redundant
- up MaxMaterialSamplers_Frag to 8
- use Orelov now he works


the major obstacle at the moment to moving to SimplerVertex/Pixel is the matrices
tbh i should probably just move over to using the newer ones

soo, maybe first lets fix a couple of things
- switch vk to column major matrices
- switch dx to using same matrix setup as vk
- move over to using SimplerVertex/Pixel

elsewhere, split
- Renderer (move the files too?)
- System (thb, Log should probably move to System)
- RenderAPI
  - dx/vulkan
- Tweak
- contrib

maybe move Texture into Base (same could go for Texture really)
tbh base of PostProcess could probably go too

#include "Renderer/DebugUtil/ResourceName.h"
Light?