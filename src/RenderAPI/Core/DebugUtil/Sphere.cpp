#include "stdafx.h"
#include "Renderer/Mesh/UnitSphere.h" // DEP_TODO: 
#include "RenderAPI/Base/State/DepthStencilState.h"
#include "RenderAPI/Device.h"

namespace Sphere
{
    Device* g_device;
    DepthStencilState* g_zTestDSS;

    const size_t MaxSpheres = 256;

    enum Pass
    {
        Pass_ZTest,
        Pass_NoZTest,

        num_Pass
    };

    DirectX::XMMATRIX g_sphereMatrix[num_Pass][MaxSpheres];
    size_t g_numSpheres[num_Pass];

    void Init(Device* device)
    {
        // nb. unusual strategy, we'd normally create the device in the pool,
        // then pass it to the renderer (also means we need only set state once).
        // having the renderer own the resource seemed more reusable in this case.
        g_device = device;

        DepthStencilStateSetup dssSetup;
        g_zTestDSS = device->CreateDepthStencilState(ResourceName("SphereZTestDSS"), dssSetup);
    }

    void BeginFrame()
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

        {
            ScopedDebugEvent scope(g_device, "ZTest");
            g_device->PushDepthStencilState(g_zTestDSS, 0);
            for (unsigned int i = 0; i < g_numSpheres[Pass_ZTest]; ++i)
                g_device->DrawUnitSphere(g_sphereMatrix[Pass_ZTest][i]);
            g_device->PopDepthStencilState();
        }

        {
            ScopedDebugEvent scope(g_device, "ZTest");
            for (unsigned int i = 0; i < g_numSpheres[Pass_NoZTest]; ++i)
                g_device->DrawUnitSphere(g_sphereMatrix[Pass_NoZTest][i]);
        }
    }

    void Done()
    {
        delete g_zTestDSS;
        g_device = NULL;
    }
}