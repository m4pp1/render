#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Light/DeviceLight.h"

void Device::SetGlobalLights(const DirectX::XMFLOAT3& ambient, const Light* lights, const size_t numLights, const LightingConfig* lightingConfig, const bool setScissorRect)
{
    ConstantBuffer* lightingPixelConstantBuffer = m_lightingPixelConstantBuffer;
    const bool useDebugs = 1;

    if (lightingConfig == NULL)
        lightingConfig = &m_lightingConfig;
    else if (lightingConfig->m_customConstantBuffer)
        lightingPixelConstantBuffer = lightingConfig->m_customConstantBuffer;

    assert(numLights == lightingConfig->m_numLights); // TODO: ultimately we could fill remainder (currently only done in Scene::SetSceneLights)

    ScissorRect dummyFullViewportRect; // TODO: this is not the proper viewport!!
    dummyFullViewportRect.left = 0;
    dummyFullViewportRect.top = 0;
    dummyFullViewportRect.right  = GetWidth()  - 1; // need to check, but i think this is how dx works
    dummyFullViewportRect.bottom = GetHeight() - 1;

    LightingPixelConstantBuffer cb;

    Camera* camera = GetCamera();

    // calculate values to restore z buffer depth to scene depth, see "ProjectionA = " in https://mynameismjp.wordpress.com/2010/09/05/position-from-depth-3/
    float zNear = camera->GetZNear();
    float zFar = camera->GetZFar();

    cb.m_depthPlanes.x = zFar / (zFar - zNear);
    cb.m_depthPlanes.y = (-zFar * zNear) / (zFar - zNear);

    cb.m_specPowerRange.x = s_specPowerRangeMin;
    cb.m_specPowerRange.y = s_specPowerRangeMax;

    cb.m_ambient = /*SRGBiseColour*/(ambient);

    ScissorRect scissorRect; // note: this is never unioned, so this can only work for configs with a single light
    for (unsigned int i = 0, mask = 1; i < lightingConfig->m_numLights; ++i, mask <<= 1)
    {
        const Light& srcLight = lights[i];
        DeviceLight& dstLight = cb.m_lights[i];

        assert(srcLight.m_isPoint == ((lightingConfig->m_lightFlagsPoint & mask) == mask)); // TODO: ultimately we could fill remainder

        dstLight.Init(srcLight, camera, dummyFullViewportRect, scissorRect);

        #ifdef LIGHT_RENDER_MARKERS
        DebugRenderLight(srcLight, camera);
        #endif
    }

    gVulkan.m_lightingGlobalUniformChain.Update(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, cb);

    if (setScissorRect)
    {
        assert(lightingConfig->m_numLights == 1);

        const ScissorRect& finalScissorRect = (lightingConfig->m_lightFlagsPoint == 1) ? scissorRect : dummyFullViewportRect;

        gVulkan.m_currCommandBuffer->SetScissor(
            finalScissorRect.left,
            finalScissorRect.top,
            finalScissorRect.GetWidth(),
            finalScissorRect.GetHeight());
    }
}
