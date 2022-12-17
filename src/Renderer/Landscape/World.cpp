// testbed for sphere based world
// probably phase in more bits of LandscapeSceneObject and Terrain later

#include "stdafx.h"
#include "Renderer/Landscape/World.h"
#include "Renderer/Mesh/UnitSphere.h"
#include "Renderer/Scene/Scene.h"
//#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "Renderer/Material/GenericMaterial.h"
#include "RenderAPI/Device.h"

#define TEXTURE

const int WorldSteps = 6;

World::World(Device* device)
{
	SetName("World");

	RasteriserStateSetup rsSetup;
	DepthStencilStateSetup dsSetup;
	BlendStateSetup bsSetup;

	std::vector<std::string> defines;
	GenericMaterialSetup matSetup;
	matSetup.m_name = "World";

#ifdef TEXTURE
	GenericMaterialTextureSetup texSetup(GenericMaterialSlotID_Diffuse0);
	texSetup.Init("ibmcgafont.tga");

	matSetup.SetTexture(ShaderType_Frag, texSetup);
#else
	matSetup.m_name = "World";
	matSetup.m_genericFrag.m_matDiffuseColour = glm::vec4(0.0f, 0.2f, 0.4f, 0);
	defines.push_back("DIFFUSE_COLOUR");
#endif

	m_sphere = new UnitSphere(device, rsSetup, dsSetup, bsSetup, WorldSteps, WorldSteps, false, false, true, 
		&matSetup, &defines,
		"WorldVertex.hlsl",
		"WorldPixel.hlsl");

	float half = 0.5f;
	m_bounds.Set(
		glm::vec3(-half, -half, -half),
		glm::vec3(+half, +half, +half));
}

World::~World()
{
	delete m_sphere;
}

void World::Render(Device* device, const ObjectRenderData& renderData, const SceneRenderPass sceneRenderPass) const
{
	m_sphere->Render(device, glm::identity_matrix());
}
