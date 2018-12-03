#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Core/Camera/Camera.h"

// TODO: stubbed for now, this is effectively what the dx11 version does too
DirectX::XMFLOAT3 SRGBiseColour(const DirectX::XMFLOAT3& colour)
{
    return colour;
}

void Device::SetGlobalLights(const DirectX::XMFLOAT3& ambient, const Light* lights, const size_t numLights, const LightingConfig* lightingConfig, const bool setScissorRect)
{
    ConstantBuffer* lightingPixelConstantBuffer = m_lightingPixelConstantBuffer;
    const bool useDebugs = 1;

    if (lightingConfig == NULL)
        lightingConfig = &m_lightingConfig;
    else if (lightingConfig->m_customConstantBuffer)
        lightingPixelConstantBuffer = lightingConfig->m_customConstantBuffer;

    assert(numLights == lightingConfig->m_numLights); // TODO: ultimately we could fill remainder (currently only done in Scene::SetSceneLights)

    #ifdef DEFERRED_LIGHTING // DEFERRED_LIGHTING_TODO: this function is for forward rendering too, scissor code shouldn't really be in here
    D3D11_RECT scissorRect;
    #endif

    LightingPixelConstantBuffer cb;

    Camera* camera = GetCamera();

    DirectX::XMMATRIX viewMatrixRotation = camera->GetViewMatrix();
    viewMatrixRotation.r[3] = DirectX::g_XMIdentityR3; // clear out the translation

    // calculate values to restore z buffer depth to scene depth, see "ProjectionA = " in https://mynameismjp.wordpress.com/2010/09/05/position-from-depth-3/
    float zNear = camera->GetZNear();
    float zFar = camera->GetZFar();

    cb.m_depthPlanes.x = zFar / (zFar - zNear);
    cb.m_depthPlanes.y = (-zFar * zNear) / (zFar - zNear);

    cb.m_specPowerRange.x = s_specPowerRangeMin;
    cb.m_specPowerRange.y = s_specPowerRangeMax;

    cb.m_ambient = SRGBiseColour(ambient);

    for (unsigned int i = 0, mask = 1; i < lightingConfig->m_numLights; ++i, mask <<= 1)
    {
        const Light& srcLight = lights[i];
        LightData& dstLightData = cb.m_lights[i];

        assert(srcLight.m_isPoint == ((lightingConfig->m_lightFlagsPoint & mask) == mask)); // TODO: ultimately we could fill remainder

        if (srcLight.m_isPoint)
        {
            // transform position to view space
            DirectX::XMVECTOR pos = DirectX::XMLoadFloat3(&srcLight.m_vector);
            pos = DirectX::XMVector3TransformCoord(pos, camera->GetViewMatrix());
            DirectX::XMStoreFloat3(&dstLightData.m_lightPosDir, pos);

            #ifdef DEFERRED_LIGHTING // DEFERRED_LIGHTING_TODO: this function is for forward rendering too, scissor code shouldn't really be in here
            scissorRect = CalcScissorRect(dstLightData.m_lightPosDir, lights[i].m_radius);
            #endif

            dstLightData.m_lightInvRadiusSquare = 1.0f / (srcLight.m_radius * srcLight.m_radius);
        }
        else
        {
            DirectX::XMVECTOR vec = DirectX::XMLoadFloat3(&srcLight.m_vector);
            vec = DirectX::XMVector3Normalize(vec);

            if (srcLight.m_worldSpaceDirectional)
            vec = DirectX::XMVector3TransformCoord(vec, viewMatrixRotation);

            DirectX::XMStoreFloat3(&dstLightData.m_lightPosDir, vec);
        }

        dstLightData.m_lightColour = SRGBiseColour(lights[i].m_colour);

        #ifdef LIGHT_RENDER_MARKERS
        DebugRenderLight(srcLight, camera);
        #endif
    }

    gVulkan.m_currLightingGlobalUniform = gVulkan.m_lightingGlobalUniformChain.Update(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, cb);

    #ifdef DEFERRED_LIGHTING // DEFERRED_LIGHTING_TODO: this function is for forward rendering too, scissor code shouldn't really be in here
    if (setScissorRect)
    {
        assert(lightingConfig->m_numLights == 1);

        if (lightingConfig->m_lightFlagsPoint == 1)
            m_immediateContext->RSSetScissorRects(1, &scissorRect);
        else
            SetDefaultScissor();
    }
    #endif
}
