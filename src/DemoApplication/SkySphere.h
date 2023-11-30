#include "stdafx.h"
#include "Renderer/Scene/Object/SceneObject.h"
#include "Renderer/Mesh/UnitSphere.h"
#include "Renderer/Material/GenericMaterial.h"

class SkySphere : public SceneObject
{
public:
    friend class SceneObject;
    struct Setup : SceneObject::Setup
    {
        Device* device;
    };

protected:
    SkySphere(const SkySphere::Setup& setup)
        : SceneObject(setup)
    {
        RasteriserStateSetup rsSetup;
        rsSetup.m_cullMode = CullMode_Front;

        DepthStencilStateSetup dsSetup;
        dsSetup.m_depthTest = false;
        dsSetup.m_stencilClear = true;

        BlendStateSetup bsSetup;

        GenericMaterialSetup matSetup;
        matSetup.m_name = "DummySky";
        matSetup.m_genericFrag.m_matDiffuseColour = glm::vec4(0.0f, 0.2f, 0.4f, 0);

        std::vector<std::string> defines;
        defines.push_back("DIFFUSE_COLOUR");

        m_unitSphere = new UnitSphere(
            setup.device, rsSetup, dsSetup, bsSetup,
            32, 32, false, !InSkyBoxPass, false,
            &matSetup, &defines,
            "GenericVertex.hlsl",
            "GenericPixel.hlsl"
        );

        if (InSkyBoxPass)
            m_sceneRenderPassMask = (1 << SceneRenderPass_SkyBox);

        float half = 0.5f;
        m_bounds.Set(
            glm::vec3(-half, -half, -half),
            glm::vec3(+half, +half, +half));

        m_scale = 100.0f;
    }

public:
    ~SkySphere()
    {
        delete m_unitSphere;
    }

    void SetPos(const glm::vec3& pos)
    {
        glm::matrix matrix = glm::scale(glm::vec3(m_scale));
        glm::matrix translateMatrix = glm::translate(pos);
        matrix = glm::mul(matrix, translateMatrix);
        SetLocalMatrix(matrix);
    }

protected:
    void Update(Scene* scene, float dt) override
    {
    }

    void Render(Device* device, const ObjectRenderData& objectRenderData, const SceneRenderPass sceneRenderPass) const override
    {
        //assert(sceneRenderPass == SceneRenderPass_SkyBox);

        device->EnablePerDrawVertexCounting(false);
        m_unitSphere->Render(device, objectRenderData.m_worldMatrix);
        device->EnablePerDrawVertexCounting(true);
    }

private:
    const bool InSkyBoxPass = true;
    UnitSphere* m_unitSphere;
    float m_scale;
};
