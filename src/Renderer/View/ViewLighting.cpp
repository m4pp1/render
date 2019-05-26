#include "stdafx.h"
#include "Renderer/View/ViewLighting.h"
#include "Renderer/DebugUtil/Locators.h"
#include "Renderer/DebugUtil/Sphere.h"
#include "Renderer/DebugUtil/Text.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/DebugUtil/Options/LightOptions.h"
#include "RenderAPI/Core/Camera/Camera.h"

ViewLighting::ViewLighting()
    : m_numGlobalLights(0)
    , m_numDeferredLights(0)
{
    // TODO: really we should have a default ambient light
}

void ViewLighting::SetGlobalLightsOnDevice(Device* device) const
{
    device->SetGlobalLights(m_ambientLight, &m_globalLights[0], m_numGlobalLights);
}

// this is a bit weird, as it'll debug render the deferred lights even it we aren't in a deferred scene.
// ideally, we'd be able to detect that.
// light rendering was previously in Device::SetGlobalLights(), which made it reliant on (non-core) debug rendering
void ViewLighting::DebugRender(Camera* camera) const
{
    #ifdef LIGHT_RENDER_MARKERS
    for (const Light* light = m_globalLights; light < m_globalLights + m_numGlobalLights; ++light)
        DebugRenderLight(*light, camera);

    for (const Light* light = m_deferredLights; light < m_deferredLights + m_numDeferredLights; ++light)
        DebugRenderLight(*light, camera);
    #endif
}

void ViewLighting::DebugRenderLight(const Light& light, Camera* camera) const
{
    // calculate world matrix for light
    DirectX::XMMATRIX worldMatrix;

    if (light.m_isPoint)
    {
        DirectX::XMVECTOR pos = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*) & light.m_vector);
        worldMatrix = DirectX::XMMatrixTranslationFromVector(pos);

        if (light.m_debugRenderflags & Light::DebugRenderFlags_Radius)
            Sphere::Queue(pos, light.m_radius, true);
    }
    else
    {
        DirectX::XMVECTOR pos = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*) & light.m_vector);
        pos = DirectX::XMVector3Normalize(pos);

        float scale = 30.0f;
        DirectX::XMMATRIX scaleMatrix = DirectX::XMMatrixScaling(scale, scale, scale);
        pos = DirectX::XMVector3TransformCoord(pos, scaleMatrix);

        worldMatrix = DirectX::XMMatrixTranslationFromVector(pos);

        // if it's a view space light
        if (light.m_worldSpaceDirectional == false)
        {
            // should probably consider making a getViewRotationMatrix available (and stored to avoid work)
            DirectX::XMMATRIX viewMatrixRotation = camera->GetViewMatrix();
            viewMatrixRotation.r[3] = DirectX::g_XMIdentityR3; // clear out the translation

            DirectX::XMMATRIX invViewMatrixRotation = DirectX::XMMatrixInverse(NULL, viewMatrixRotation);
            worldMatrix *= invViewMatrixRotation;
        }
    }

    // output using debug mechanisms
    if (light.m_debugRenderflags & Light::DebugRenderFlags_Locator)
    {
        DirectX::XMMATRIX locatorMatrix;

        if (light.m_isPoint)
            locatorMatrix = DirectX::XMMatrixScaling(light.m_radius, light.m_radius, light.m_radius);
        else
            locatorMatrix = DirectX::XMMatrixIdentity();

        locatorMatrix *= worldMatrix;

        Locators::Queue(locatorMatrix);
    }

    #ifdef LIGHT_STORE_NAME
    if (light.m_debugRenderflags & Light::DebugRenderFlags_Name)
    {
        DirectX::XMFLOAT4 colour;
        colour.x = light.m_colour.x;
        colour.y = light.m_colour.y;
        colour.z = light.m_colour.z;
        colour.w = 1.0f;

        Text::Render3D(light.GetName(), worldMatrix.r[3], colour);
    }
    #endif
}
