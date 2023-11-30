// testbed for sphere based world
// probably phase in more bits of LandscapeSceneObject and Terrain later

#include "stdafx.h"
#include "Renderer/Landscape/World.h"
#include "Renderer/Mesh/UnitSphere.h"
#include "Renderer/Mesh/UnitCube.h"
#include "Renderer/Scene/Scene.h"
#include "RenderAPI/Core/Camera/Camera.h"
//#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "Renderer/Material/GenericMaterial.h"
#include "RenderAPI/Device.h"
#include "System/ConfigFile.h"

#define TEXTURE

const int WorldSteps = 6;
const float CubeScale = 50.0f;

World::World(const Setup& setup)
	: SceneObject(setup)
	, m_sphere(nullptr)
	, m_cube(nullptr)
{
	SetName("World");

	const ConfigFile::Section* worldSection = setup.config->GetSection("world");
	const char* heightMap = worldSection->GetValue("heightmap");

	RasteriserStateSetup rsSetup;
	rsSetup.m_cullMode = CullMode_Front;

	DepthStencilStateSetup dsSetup;
	BlendStateSetup bsSetup;
	bsSetup.m_blendMode = BlendMode_Alpha;

	std::vector<std::string> defines;
	MaterialSetup matSetup;
	matSetup.m_name = "World";

#ifdef TEXTURE
	MaterialTextureSetup texSetup("g_diffuseTexture");
	//texSetup.Init("ibmcgafont.tga");
	texSetup.Init(heightMap);

	matSetup.SetTexture(ShaderType_Frag, texSetup);
#else
	matSetup.m_name = "World";
	matSetup.m_genericFrag.m_matDiffuseColour = glm::vec4(0.0f, 0.2f, 0.4f, 0);
	defines.push_back("DIFFUSE_COLOUR");
	defines.push_back("LIGHTING"); // for vPositionView
#endif


#if !defined(DEFERRED_LIGHTING) // TODO: ? (from Terrain.cpp)
	// triggers code in Device::Compile(), which adds individual defines by lightingConfig
	defines.push_back("LIGHTING");
	// enable features
	defines.push_back("AMBIENT_LIGHTING");
	defines.push_back("DIFFUSE_LIGHTING");
	//defines.push_back("SPECULAR_LIGHTING");
#endif

#if 0
	m_sphere = new UnitSphere(device, rsSetup, dsSetup, bsSetup, WorldSteps, WorldSteps, false, false, true, 
		&matSetup, &defines,
		"WorldVertex.hlsl",
		"WorldPixel.hlsl");
#else
	matSetup.AddConstantBuffer("cbData", ShaderType_Frag, &m_cbuffer, sizeof(m_cbuffer));

	m_cube = new UnitCube(setup.device, rsSetup, dsSetup, bsSetup,
		&matSetup, &defines,
		"RayMarchVertex.hlsl",
		"RayMarchPixel.hlsl");
#endif

	float half = 0.5f * CubeScale;
	m_bounds.Set(
		glm::vec3(-half, -half, -half),
		glm::vec3(+half, +half, +half));
	SetLocalMatrix(glm::scale(glm::vec3(CubeScale)));

	m_cbuffer.m_uvScale = 1.0f;
	m_cbuffer.m_sampleZ = 0.0f;
	RegisterRangedFloat("World.UVScale", m_cbuffer.m_uvScale, 0.0f, 10.0f);
	RegisterRangedFloat("World.Z", m_cbuffer.m_sampleZ, 0.0f, 1.0f);
}

World::~World()
{
	delete m_sphere;
	delete m_cube;
}

void World::PreRender(Device* device, Camera* camera)
{
	// update local cbuffer
	m_cbuffer.m_eyePos = camera->GetEyePos();
	m_cbuffer.m_viewMatrix = glm::transpose(camera->GetViewMatrix());

	// write it
	Material* material = m_cube->GetMaterial();
	size_t handle = device->GetMaterialUnformBufferHandle(material, ShaderType_Frag, "cbData"); // clearly we could cache this
	CBuffer* pcb = (CBuffer*)device->MapMaterialUniformBuffer(material, ShaderType_Frag, handle);
	memcpy(pcb, &m_cbuffer, sizeof(m_cbuffer));
	device->UnmapMaterialUniformBuffer(material, ShaderType_Frag, handle);
}

void World::Render(Device* device, const ObjectRenderData& renderData, const SceneRenderPass sceneRenderPass) const
{
	if (m_sphere)
		m_sphere->Render(device, glm::identity_matrix());

	if (m_cube)
	{
		//m_cube->Render(device, glm::identity_matrix());
		//m_cube->Render(device, glm::scale(glm::vec3(CubeScale)));
		m_cube->Render(device, renderData.m_worldMatrix);
	}
}
