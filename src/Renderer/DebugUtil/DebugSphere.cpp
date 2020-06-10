// would be nice if these could be semi-transparent, which implies: set a blend mode, vertex colour on UnitSphere
#include "stdafx.h"
#include "Renderer/DebugUtil/DebugSphere.h"
#if !defined ANDROID
#include "Renderer/Mesh/UnitSphere.h"
#endif
#include "Renderer/Material/GenericMaterial.h"
#include "RenderAPI/Device.h"
#include "Maths/MiscGLM.h"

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
    glm::matrix g_sphereMatrix[num_Pass][MaxSpheres];
    size_t g_numSpheres[num_Pass];

    void Init(Device* device)
    {
#if !defined ANDROID
        g_device = device;

        GenericMaterialSetup materialSetup;
        materialSetup.m_name = "Sphere"; // TODO: material ctor should take name?
        materialSetup.m_genericFrag.m_matDiffuseColour = glm::vec4(1.0f, 1.0f, 1.0f, Opacity);
        materialSetup.AddDefine(ShaderType_Frag, ShaderDefine("DIFFUSE_COLOUR", "1"));

        for (int pass = 0; pass < num_Pass; ++pass)
        {
            RasteriserStateSetup rsSetup;
            DepthStencilStateSetup dsSetup;
            BlendStateSetup bsSetup;

            rsSetup.m_wireframe = true;
            dsSetup.m_depthWrite = false;
            bsSetup.m_blendMode = BlendMode_Alpha;

            if (pass == Pass_NoZTest)
                dsSetup.m_depthTest = false;

            g_unitSphere[pass] = new UnitSphere(device, rsSetup, dsSetup, bsSetup, SphereSubdiv, SphereSubdiv, false, false, false, &materialSetup);
        }
#endif
    }

    void BeginView()
    {
        for(unsigned int i = 0; i < num_Pass; ++i)
            g_numSpheres[i] = 0;
    }

    void Queue(const glm::vec3& pos, const float radius, const bool zTest)
    {
        glm::matrix matrix = glm::scale(glm::vec3(radius));
        matrix = glm::mul(matrix, glm::translate(pos));

        Pass pass = zTest ? Pass_ZTest : Pass_NoZTest;
        assert(g_numSpheres[pass] < MaxSpheres);
        size_t nSphere = g_numSpheres[pass]++;
        g_sphereMatrix[pass][nSphere] = matrix;
    }

    void RenderAll()
    {
#if !defined ANDROID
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
#endif
    }

    void Done()
    {
#if !defined ANDROID
        for (int pass = 0; pass < num_Pass; ++pass)
            delete g_unitSphere[pass];
#endif

        g_device = NULL;
    }
}