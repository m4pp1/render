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

VertexBuffer* Device::CreateVertexBuffer(const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, class VertexLayout* layout, const bool isDynamic)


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

    Mesh* newMesh = new Mesh(
        vertexBuffer,
        indexBuffer,
        numIndices,
        vertexShader,
        pixelShader,
        animSet,
        material,
        bounds,
#ifdef MESH_DEBUG
        &debugData);
#else
        NULL);
#endif 

    void BeginFrame(ViewVars* customViewVars = NULL);
    void BeginScenePass(const SceneRenderPass sceneRenderPass);
    void EndScenePass();

void Scene::RenderPass(Device* device, const SceneRenderPass sceneRenderPass) const
{
    ScopedDebugEvent scope(device, GetSceneRenderPassName(sceneRenderPass));

    device->BeginScenePass(sceneRenderPass);

    m_sceneRenderer->RenderPass(device, sceneRenderPass);

    device->EndScenePass();
}

void View::Render(Device* device, Camera* camera, Scene& scene, const ViewLighting& viewLighting)
{
    InternalRender(device, camera, scene, viewLighting, NULL);
}

void View::InternalRender(Device* device, Camera* camera, Scene& scene, const ViewLighting& viewLighting, Device::ViewVars* viewVars)
    device->BeginFrame(viewVars);
    device->SetCamera(camera);
    device->SetPerFrameConstants();
    viewLighting.SetOnDevice(device);

    scene.Render(device);


float3 pos;
float2 uv;

int index;


mesh->mNumVertices = 24
structSize = 20
bufferSize = 480
= 120 floats (fair enough)
dst,120
	yup, those look like vertices

indices are UINT32	
bufferSize = 288

vkCmdDrawIndexed() index size (4) * (firstIndex (0) + indexCount (72)) + binding offset (0) = an ending offset of 288 bytes, which is greater than the index buffer size (12). 
The Vulkan spec states: (indexSize * (firstIndex + indexCount) + offset) must be less than or equal to the size of the bound index buffer, with indexSize being based on the type specified by indexType, where the index buffer, indexType, and offset are specified via vkCmdBindIndexBuffer (https://www.khronos.org/registry/vulkan/specs/1.1-extensions/html/vkspec.html#VUID-vkCmdDrawIndexed-indexSize-00463)

bufferSize = 288
structSize = 4
num = 72

k, the vertex buffer isn't getting set properly
first draw sets 
	vertex buffer 156
	index buffer 161
next somehow also sets the same vertex buffer :P

so index buffer has 72 entries
values are 0..47
whereas vertex buffer only has 24 entries

dstIndices = { size=72 }
can also see the data in hte built array going up to 48

mesh->mNumFaces = 24
ok, so for 24 faces, it's duped them all up and made 72 vertices

k, even in the original data
mesh->mFaces[23]
	mNumIndices = 3
	mIndices = 47, 45, 44

this also seems unlikely
		mNumVertices	24	unsigned int
		mNumFaces	24	unsigned int

filename = 0x00007ff60ac2c718 "models\\cube\\normal\\cube.fbx"
looking in the corresponding .dae
	pos
		24 floats of pos (not quite sure what tha means!)
		8 * 3 = 24
		so there are 8 points with 3 components = 24 floats
	normal
		72 floats
		24 rows of 3 = 72
	polylist of 6 quads, each have 4 vertices

ok, looking at
	(mesh)->mVertices,48
it really looks like there are 48 vertices

yet, during loading
srcScene->mNumMeshes = 1
srcScene->mMeshes[0]
		mPrimitiveTypes	4	unsigned int
		mNumVertices	48	unsigned int
		mNumFaces	24	unsigned int


Mesh* AssImpLoadMesh(const struct aiMesh* mesh, const ResourceParams& params, const struct aiMaterial* srcMaterial, Material* material, const struct aiScene* srcScene, const struct aiNode* meshNode)
{
    if (AssImpLoaderHack_Get() == ClaraCubeWithDuplicatedVertices)
        const_cast<aiMesh*>(mesh)->mNumVertices = 24; // hack for cube.fbx

this needs implementing:
void Device::SetObjectRenderData(const ObjectRenderData& renderData)


void Device::BuildPerObjectVertexConstantBuffer(PerObjectVertexConstantBuffer* cb, const DirectX::XMMATRIX& worldMatrix, Camera* camera)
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

first loaded geom render (no materials, fixed fmt)

- add data/shaders/shader.*
- Device::BeginFrame() is effectively a new func
- Device::BeginView()/EndView() should always have been there
- View::InternalRender() now calls BeginView/EndView (not BeginFrame())
- AssImpLoaderHacks had an error, halfing the vertex count :S
- AssImpMeshLoader hacks the vertex format, so i can reuse existing vertex format
- CommandBuffer::BindIndexBuffer() can accept 32bit index buffers
- DeviceVulkan
  - RENDER_STUB_GEOMETRY disabled
  - drops colour, for ease of use here
  - splits frame render into two: StubBeginDraw() and StubEndDraw()
    frame render calls happen between the two
  - keeps a couple of vars accross the frame render
  - RecordCommandBuffer() also splits in two
  - VulkanVertexLayout placeholder
  - VulkanGenericBuffer helper
  - VulkanVertexBuffer, CreateVertexBuffer(), SetVertexBuffer()
  - VulkanIndexBuffer, CreateIndexBuffer(), SetIndexBuffer()
  - BeginFrame() starts render, Present() ends it


  ###

# called by Water.cpp
DirectX::XMMATRIX Device::BuildWorldViewProjectionMatrix(const DirectX::XMMATRIX& worldMatrix, Camera* camera)
{
	PerObjectVertexConstantBuffer cb;

	BuildPerObjectVertexConstantBuffer(&cb, worldMatrix, camera);

	return cb.m_worldViewProjection;
}

# called from SetObjectRenderData
# ie. it's called every object currently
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

# m_worldMatrix not used outside this function
void Device::SetObjectRenderData(const ObjectRenderData& renderData)
{
	/*m_worldMatrix = renderData.m_worldMatrix;

	Camera* camera = GetCamera();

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
}

so, really
- BeginView() should set the view and proj matrices in my global UB
- SetObjectRenderData() should set push buffer


	m_modelMatrix = glm::rotate(glm::mat4(1.0f), time * glm::radians(90.0f), glm::vec3(0.0f, 0.0f, 1.0f));

	PushConstants pushConstants;
	pushConstants.model = m_modelMatrix;
	commandBuffer->PushConstants(m_pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, &pushConstants, sizeof(pushConstants));

void Device::SetCamera(Camera* camera)
void Device::SetObjectRenderData(const ObjectRenderData& renderData)

viewTranspose
+		[0]	{m128_f32=0x0000007da110afc0 {1.00000000, 0.000000000, 0.000000000, 0.000000000} m128_u64=0x0000007da110afc0 {...} ...}	__m128
+		[1]	{m128_f32=0x0000007da110afd0 {0.000000000, 1.00000000, 0.000000000, 0.000000000} m128_u64=0x0000007da110afd0 {...} ...}	__m128
+		[2]	{m128_f32=0x0000007da110afe0 {0.000000000, 0.000000000, 1.00000000, 1.00000000} m128_u64=0x0000007da110afe0 {...} ...}	__m128
+		[3]	{m128_f32=0x0000007da110aff0 {0.000000000, 0.000000000, 0.000000000, 1.00000000} m128_u64=0x0000007da110aff0 {...} ...}	__m128

projTranspose
+		[0]	{m128_f32=0x0000007da110b020 {-nan(ind), 0.000000000, 0.000000000, 0.000000000} m128_u64=0x0000007da110b020 {...} ...}	__m128
+		[1]	{m128_f32=0x0000007da110b030 {0.000000000, 2.41421342, 0.000000000, 0.000000000} m128_u64=0x0000007da110b030 {...} ...}	__m128
+		[2]	{m128_f32=0x0000007da110b040 {0.000000000, 0.000000000, 1.00001001, -0.100001000} m128_u64=0x0000007da110b040 {...} ...}	__m128
+		[3]	{m128_f32=0x0000007da110b050 {0.000000000, 0.000000000, 1.00000000, 0.000000000} m128_u64=0x0000007da110b050 {...} ...}	__m128

ubo.view
+		[0]	{x=1.00000000 y=0.000000000 z=0.000000000 ...}	glm::vec<4,float,0>
+		[1]	{x=0.000000000 y=1.00000000 z=0.000000000 ...}	glm::vec<4,float,0>
+		[2]	{x=0.000000000 y=0.000000000 z=1.00000000 ...}	glm::vec<4,float,0>
+		[3]	{x=0.000000000 y=0.000000000 z=0.000000000 ...}	glm::vec<4,float,0>
ubo.proj
+		[0]	{x=-nan(ind) y=0.000000000 z=0.000000000 ...}	glm::vec<4,float,0>
+		[1]	{x=0.000000000 y=2.41421342 z=0.000000000 ...}	glm::vec<4,float,0>
+		[2]	{x=0.000000000 y=0.000000000 z=1.00001001 ...}	glm::vec<4,float,0>
+		[3]	{x=0.000000000 y=0.000000000 z=1.00000000 ...}	glm::vec<4,float,0>

vs original
view
+		[0]	{x=1.00000000 y=0.000000000 z=-0.000000000 ...}	glm::vec<4,float,0>
+		[1]	{x=-0.000000000 y=1.00000000 z=-0.000000000 ...}	glm::vec<4,float,0>
+		[2]	{x=0.000000000 y=0.000000000 z=1.00000000 ...}	glm::vec<4,float,0>
+		[3]	{x=-0.000000000 y=-0.000000000 z=-2.00000000 ...}	glm::vec<4,float,0>
proj
+		[0]	{x=1.81066012 y=0.000000000 z=0.000000000 ...}	glm::vec<4,float,0>
+		[1]	{x=0.000000000 y=-2.41421342 z=0.000000000 ...}	glm::vec<4,float,0>
+		[2]	{x=0.000000000 y=0.000000000 z=-1.01010108 ...}	glm::vec<4,float,0>
+		[3]	{x=0.000000000 y=0.000000000 z=-0.101010107 ...}	glm::vec<4,float,0>
