// this is repurposed code from my main(), so a bit messy

#include "stdafx.h"
#include "Renderer/Scene/Object/SphereSceneObject.h"
#include "RenderAPI/Base/State/RasteriserStateSetup.h"
#include "RenderAPI/Base/State/DepthStencilStateSetup.h"
#include "RenderAPI/Base/State/BlendStateSetup.h"
#include "Renderer/Material/GenericMaterial.h"
#include "Renderer/Scene/SceneRenderPass.h"
#include "Renderer/Mesh/UnitSphere.h"
#include "RenderAPI/Device.h"

#if 0
SphereSceneObject::SphereSceneObject(Device* device, const glm::vec4& colour, const float scale, const bool inSkyBoxPass)
    : m_scale(scale)
{
    SetName("StubObject");

    RasteriserStateSetup rsSetup;
    rsSetup.m_cullMode = CullMode_Front;

    DepthStencilStateSetup dsSetup;
    dsSetup.m_depthTest = false;
    dsSetup.m_stencilClear = true;

    BlendStateSetup bsSetup;

    GenericMaterialSetup matSetup;
    matSetup.m_name = "DummySky";
    matSetup.m_genericFrag.m_matDiffuseColour = /*glm::vec4(0.0f, 0.2f, 0.4f, 0)*/colour;

    std::vector<std::string> defines;
    defines.push_back("DIFFUSE_COLOUR");

    m_unitSphere = new UnitSphere(
            device, rsSetup, dsSetup, bsSetup,
            32, 32, false, !inSkyBoxPass, false,
            &matSetup, &defines,
            "GenericVertex.hlsl",
            "GenericPixel.hlsl"
    );

    if (inSkyBoxPass)
        m_sceneRenderPassMask = (1 << SceneRenderPass_SkyBox);

    float half = 0.5f;
    m_bounds.Set(
            glm::vec3(-half, -half, -half),
            glm::vec3(+half, +half, +half));

    // fudge?!
    SetPos(glm::vec3(0,0,0));
}

SphereSceneObject::~SphereSceneObject()
{
    delete m_unitSphere;
}

void SphereSceneObject::SetPos(const glm::vec3& pos)
{
    glm::matrix matrix = glm::scale(glm::vec3(m_scale));
    glm::matrix translateMatrix = glm::translate(pos);
    matrix = glm::mul(matrix, translateMatrix);
    SetLocalMatrix(matrix);
}

void SphereSceneObject::Render(Device* device, const ObjectRenderData& objectRenderData, const SceneRenderPass sceneRenderPass) const
{
    //assert(sceneRenderPass == SceneRenderPass_SkyBox);
    m_unitSphere->Render(device, objectRenderData.m_worldMatrix);
}
#endif