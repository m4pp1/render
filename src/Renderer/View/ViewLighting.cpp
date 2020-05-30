#include "stdafx.h"
#include "Renderer/View/ViewLighting.h"
#include "Renderer/DebugUtil/Options/LightOptions.h"
#include "Renderer/DebugUtil/DebugLocator.h"
#include "Renderer/DebugUtil/DebugSphere.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Camera/Camera.h"

#include "Renderer/DebugUtil/DebugBounds.h"
#include "Maths/Bounds.h"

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

// light rendering was previously in Device::SetGlobalLights(), which made it reliant on (non-core) debug rendering
void ViewLighting::DebugRender(Camera* camera, const bool isDeferredView) const
{
    #ifdef LIGHT_RENDER_MARKERS
    for (const Light* light = m_globalLights; light < m_globalLights + m_numGlobalLights; ++light)
        DebugRenderLight(*light, camera);

    if (isDeferredView)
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
        {
            DebugSphere::Queue(pos, light.m_radius, true);

            #if 0 // debug render test
            Bounds bounds;
            float r = light.m_radius;
            bounds.Set(
                DirectX::XMVECTOR(DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-r, -r, -r))),
                DirectX::XMVECTOR(DirectX::XMLoadFloat3(&DirectX::XMFLOAT3( r,  r,  r))));
            DebugBounds::Queue(bounds, DirectX::XMMatrixTranslation(light.m_vector.x, light.m_vector.y, light.m_vector.z));
            #endif
        }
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
            DirectX::XMMATRIX viewMatrixRotation = (DirectX::XMMATRIX&)camera->GetViewMatrix();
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

        DebugLocator::Queue(locatorMatrix);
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
