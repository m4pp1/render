#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Light/DeviceLight.h"

// TODO: stubbed for now, this is effectively what the dx11 version does too
DirectX::XMFLOAT3 SRGBiseColour(const DirectX::XMFLOAT3& colour)
{
    return colour;
}

// TODO:fairly clunky copy of the one in Device_DX11.cpp, ideally this would be common code and use a common rect struct
//
// https://books.google.co.uk/books?id=KfrRBQAAQBAJ&pg=PA526&lpg=PA526&dq=calculate+scissor+rect+for+light&source=bl&ots=PPCNJNY2mc&sig=_bJBi7CEUFLl8RJitbVTOJRNRU0&hl=en&sa=X&ved=0ahUKEwjxhbzB0a_RAhVGcRQKHSqvBSgQ6AEIKTAC#v=onepage&q=calculate%20scissor%20rect%20for%20light&f=false
// aka https://searchcode.com/codesearch/view/10329912/
// however, http://gamedevs.org/uploads/deferred-shading-tutorial.pdf does look more promising
VkRect2D CalcScissorRect(const DirectX::XMFLOAT3& posVS, const float radius, const Camera* camera, const VkRect2D& fullViewportRect)
{
    float zNear = camera->GetZNear();
    float zFar = camera->GetZFar();

    const DirectX::XMMATRIX& proj = camera->GetProjMatrix();

    DirectX::XMFLOAT4 centreVS = DirectX::XMFLOAT4(posVS.x, posVS.y, posVS.z, 1.0f);

    // find extents of sphere
    DirectX::XMFLOAT4 lVS(centreVS);
    DirectX::XMFLOAT4 rVS(centreVS);
    DirectX::XMFLOAT4 tVS(centreVS);
    DirectX::XMFLOAT4 bVS(centreVS);

    lVS.x -= radius;
    rVS.x += radius;
    tVS.y += radius;
    bVS.y -= radius;

    // for each of these points, determine if the (unsigned) larger is on the near or far plane and choose appropriately.
    // (when we perspective project the shape (imagine for a cube) the screen space extents differ at the near and far planes.
    // eg. a 3d cube wholy on the left hand side of the screen will have a larger x on the right hand side at the far plane than at the near plane)
    lVS.z = (lVS.x < 0.0f) ? (lVS.z - radius) : (lVS.z + radius);
    rVS.z = (rVS.x < 0.0f) ? (rVS.z + radius) : (rVS.z - radius);
    tVS.z = (tVS.y < 0.0f) ? (tVS.z + radius) : (tVS.z - radius);
    bVS.z = (bVS.y < 0.0f) ? (bVS.z - radius) : (bVS.z + radius);

    // z clip plane clamp
    lVS.z = std::min(std::max(lVS.z, zNear), zFar);
    rVS.z = std::min(std::max(rVS.z, zNear), zFar);
    tVS.z = std::min(std::max(tVS.z, zNear), zFar);
    bVS.z = std::min(std::max(bVS.z, zNear), zFar);

    // convert to clipspace using (just the fov from) perspective transform
    float lCS = lVS.x * proj.r[0].m128_f32[0] / lVS.z;
    float rCS = rVS.x * proj.r[0].m128_f32[0] / rVS.z;
    float tCS = tVS.y * proj.r[1].m128_f32[1] / tVS.z;
    float bCS = bVS.y * proj.r[1].m128_f32[1] / bVS.z;

    // 2d clip space clamp
    lCS = std::min(std::max(lCS, -1.0f), 1.0f);
    rCS = std::min(std::max(rCS, -1.0f), 1.0f);
    tCS = std::min(std::max(tCS, -1.0f), 1.0f);
    bCS = std::min(std::max(bCS, -1.0f), 1.0f);

    // convert to screen coordinates (ie. 0..1)
    float lSS = lCS * 0.5f + 0.5f;
    float rSS = rCS * 0.5f + 0.5f;
    float tSS = tCS * 0.5f + 0.5f;
    float bSS = bCS * 0.5f + 0.5f;

    // flip Y
    tSS = 1.0f - tSS;
    bSS = 1.0f - bSS;

    // scale up to screen coordinates
    float w = (float)(fullViewportRect.extent.width);
    float h = (float)(fullViewportRect.extent.height);

    lSS *= w;
    rSS *= w;
    tSS *= h;
    bSS *= h;

    // finally, convert to integers and fill structure
    VkRect2D rect;
    rect.offset.x = fullViewportRect.offset.x + (uint32_t)lSS;
    rect.offset.y = fullViewportRect.offset.y + (uint32_t)tSS;
    rect.extent.width = (uint32_t)rSS - (uint32_t)lSS;
    rect.extent.height = (uint32_t)bSS - (uint32_t)tSS;
    return rect;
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

    //#ifdef DEFERRED_LIGHTING // DEFERRED_LIGHTING_TODO: this function is for forward rendering too, scissor code shouldn't really be in here
    VkRect2D dummyFullViewportRect; // TODO: this is not the proper viewport!!
    dummyFullViewportRect.offset.x = dummyFullViewportRect.offset.y = 0;
    dummyFullViewportRect.extent.width = GetWidth();
    dummyFullViewportRect.extent.height = GetHeight();
    VkRect2D scissorRect;
    //#endif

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
        DeviceLight& dstLightData = cb.m_lights[i];

        assert(srcLight.m_isPoint == ((lightingConfig->m_lightFlagsPoint & mask) == mask)); // TODO: ultimately we could fill remainder

        if (srcLight.m_isPoint)
        {
            // transform position to view space
            DirectX::XMVECTOR pos = DirectX::XMLoadFloat3(&srcLight.m_vector);
            pos = DirectX::XMVector3TransformCoord(pos, camera->GetViewMatrix());
            DirectX::XMStoreFloat3(&dstLightData.m_lightPosDir, pos);

            //#ifdef DEFERRED_LIGHTING // DEFERRED_LIGHTING_TODO: this function is for forward rendering too, scissor code shouldn't really be in here
            scissorRect = CalcScissorRect(dstLightData.m_lightPosDir, lights[i].m_radius, camera, dummyFullViewportRect);
            //#endif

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

    gVulkan.m_lightingGlobalUniformChain.Update(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, cb);

    //#ifdef DEFERRED_LIGHTING // DEFERRED_LIGHTING_TODO: this function is for forward rendering too, scissor code shouldn't really be in here
    if (setScissorRect)
    {
        assert(lightingConfig->m_numLights == 1);

        const VkRect2D& finalScissorRect = (lightingConfig->m_lightFlagsPoint == 1) ? scissorRect : dummyFullViewportRect;

        gVulkan.m_currCommandBuffer->SetScissor(
            finalScissorRect.offset.x,
            finalScissorRect.offset.y,
            finalScissorRect.extent.width,
            finalScissorRect.extent.height);
    }
    //#endif
}
