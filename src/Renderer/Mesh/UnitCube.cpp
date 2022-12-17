#include "stdafx.h"
#include "Renderer/Mesh/UnitCube.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/IndexBuffer.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Shader/VertexShader.h"
#include "RenderAPI/Base/Shader/PixelShader.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Device.h"

// cube_triangulate.dae
// obviously no uvs or normals for now :(
glm::vec3 gCubeVertices[] =
{
	glm::vec3(-0.5f,  0.5f,  0.5f),
	glm::vec3( 0.5f,  0.5f,  0.5f),
	glm::vec3(-0.5f, -0.5f,  0.5f),
	glm::vec3( 0.5f, -0.5f,  0.5f),
	glm::vec3(-0.5f,  0.5f, -0.5f),
	glm::vec3( 0.5f,  0.5f, -0.5f),
	glm::vec3(-0.5f, -0.5f, -0.5f),
	glm::vec3( 0.5f, -0.5f, -0.5f),
};

int gCubeIndices[] =
{
	0, 2, 3,
	0, 3, 1,
	0, 1, 5,
	0, 5, 4,
	6, 7, 3,
	6, 3, 2,
	0, 4, 6,
	0, 6, 2,
	3, 7, 5,
	3, 5, 1,
	5, 7, 6,
	5, 6, 4,
};

const size_t NumCubeVertices = ARRAY_SIZE(gCubeVertices);
const int NumCubeIndices = ARRAY_SIZE(gCubeIndices);

UnitCube::UnitCube(
	Device* device,
	const RasteriserStateSetup& rsSetup,
	const DepthStencilStateSetup& dsSetup,
	const BlendStateSetup& bsSetup,
	const MaterialSetup* materialSetup,
	std::vector<std::string>* defines,
	const char* vertShaderFilename,
	const char* fragShaderFilename)
{
	vertShaderFilename = vertShaderFilename ? vertShaderFilename : "GenericVertex.hlsl";
	fragShaderFilename = fragShaderFilename ? fragShaderFilename : "GenericPixel.hlsl";

	ShaderCodeSetup vertexSetup(ShaderType_Vert, vertShaderFilename, materialSetup ? &materialSetup->GetDefines(ShaderType_Vert) : nullptr);
	ShaderCodeSetup pixelSetup(ShaderType_Frag, fragShaderFilename, materialSetup ? &materialSetup->GetDefines(ShaderType_Frag) : nullptr); // nb. if no defines, will just fill with white

	if (defines)
	{
		for (std::vector<std::string>::const_iterator iter = defines->begin(); iter != defines->end(); ++iter)
		{
			vertexSetup.AddDefine(iter->c_str(), "1");
			pixelSetup.AddDefine(iter->c_str(), "1");
		}
	}

	VertexLayoutSetup layoutSetup;
	size_t layoutSize = 0;

	layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
	layoutSize += sizeof(glm::vec3);

	PipelineStateSetup pipelineStateSetup(layoutSetup, vertexSetup, pixelSetup, DeviceTopology_TriList);
	pipelineStateSetup.m_rasterisation = rsSetup;
	pipelineStateSetup.m_depthStencil = dsSetup;
	pipelineStateSetup.m_defaultBlend = bsSetup;

	m_pipeline = device->CreatePipelineState(ResourceName("UnitCube"), pipelineStateSetup);

	m_vertexBuffer = device->CreateVertexBuffer(ResourceName("UnitCubeVB"), gCubeVertices, (uint)sizeof(glm::vec3), (uint)NumCubeVertices, layoutSetup, false);
	m_indexBuffer = device->CreateIndexBuffer(ResourceName("UnitCubeIB"), gCubeIndices, NumCubeIndices);

	m_material = MaterialManager::GetAndAddRef(materialSetup->m_name);
	if (!m_material)
		m_material = MaterialManager::Alloc(m_pipeline, *materialSetup);
}

UnitCube::~UnitCube()
{
	delete m_vertexBuffer;
	delete m_indexBuffer;

	if (m_material)
		MaterialManager::Free(m_material);

	Device::Get()->DestroyPipelineState(m_pipeline);
}

void UnitCube::Render(Device* device, const glm::matrix& matrix)
{
	device->SetPipelineState(m_pipeline);

	device->SetVertexBuffer(m_vertexBuffer);
	device->SetIndexBuffer(m_indexBuffer);

	if (m_material)
		device->SetMaterial(m_material);

	device->SetObjectRenderData(ObjectRenderData(matrix));
	device->DrawIndexed((uint)NumCubeIndices, 0, 0);
}
