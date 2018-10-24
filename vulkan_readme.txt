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
  - VulkanVertexBuffer, CreateVertexBuffer()
  - VulkanIndexBuffer, CreateIndexBuffer()
  - BeginFrame() starts render, Present() ends it