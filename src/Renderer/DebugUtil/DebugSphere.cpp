// would be nice if these could be semi-transparent, which implies: set a blend mode, vertex colour on UnitSphere
#include "stdafx.h"
#include "Renderer/DebugUtil/DebugSphere.h"
#include "Renderer/Mesh/UnitSphere.h"
#include "Renderer/Material/GenericMaterial.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"

namespace DebugSphere
{
    Device* g_device;

    const int SphereSubdiv = 12;
    const size_t MaxSpheres = 256;
    const float Opacity = 0.1f;

    enum Pass
    {
        Pass_ZTest,
        Pass_NoZTest,

        num_Pass
    };

    UnitSphere* g_unitSphere[num_Pass];
    Material* g_material;
    DirectX::XMMATRIX g_sphereMatrix[num_Pass][MaxSpheres];
    size_t g_numSpheres[num_Pass];

    void Init(Device* device)
    {
        g_device = device;

        GenericMaterialSetup materialSetup;
        materialSetup.m_name = "Sphere"; // TODO: material ctor should take name?
        materialSetup.m_genericFrag.m_matDiffuseColour = DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, Opacity);
        materialSetup.AddDefine(ShaderType_Frag, ShaderDefine("DIFFUSE_COLOUR", "1"));
        g_material = MaterialManager::Alloc(materialSetup);

        for (int pass = 0; pass < num_Pass; ++pass)
        {
            RasteriserStateSetup rsSetup;
            DepthStencilStateSetup dsSetup;
            BlendStateSetup bsSetup;

            rsSetup.m_wireframe = true;
            dsSetup.m_depthWrite = false;
            bsSetup.AlphaBlend = true;

            if (pass == Pass_NoZTest)
                dsSetup.m_depthTest = false;

            g_unitSphere[pass] = new UnitSphere(device, rsSetup, dsSetup, bsSetup, SphereSubdiv, SphereSubdiv, false, false, false, g_material);
        }
    }

    void BeginView()
    {
        for(unsigned int i = 0; i < num_Pass; ++i)
            g_numSpheres[i] = 0;
    }

    void Queue(const DirectX::XMVECTOR pos, const float radius, const bool zTest)
    {
        DirectX::XMMATRIX matrix = DirectX::XMMatrixScaling(radius, radius, radius);
        matrix *= DirectX::XMMatrixTranslationFromVector(pos);

        Pass pass = zTest ? Pass_ZTest : Pass_NoZTest;
        assert(g_numSpheres[pass] < MaxSpheres);
        size_t nSphere = g_numSpheres[pass]++;
        g_sphereMatrix[pass][nSphere] = matrix;
    }

    void RenderAll()
    {
        ScopedDebugEvent scope(g_device, "Spheres");

        for (int pass = 0; pass < num_Pass; ++pass)
        {
            ScopedDebugEvent scope(g_device, (pass == Pass_ZTest) ? "ZTest" : "NoZTest");

            for (unsigned int i = 0; i < g_numSpheres[pass]; ++i)
            {
                // clearly a lot of redundant state setting, currently not an issue
                g_unitSphere[pass]->Render(g_device, g_sphereMatrix[pass][i]);
            }
        }
    }

    void Done()
    {
        for (int pass = 0; pass < num_Pass; ++pass)
            delete g_unitSphere[pass];

        MaterialManager::Free(g_material);

        g_device = NULL;
    }
}