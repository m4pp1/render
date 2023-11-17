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
    const bool setScissorRect = false;
    device->SetGlobalLights(m_ambientLight, &m_globalLights[0], m_numGlobalLights, nullptr, setScissorRect);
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
    glm::matrix worldMatrix;

    if (light.m_isPoint)
    {
        glm::vec3 pos = light.m_vector;
        worldMatrix = glm::translate(pos);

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
#if 1
        if (light.m_worldSpaceDirectional)
        {
            worldMatrix = glm::translate(-light.m_vector);
        }
        else
        {
            // viewspace
            glm::vec4 vsDir(light.m_vector, 0);
            glm::vec4 wsDir;
            #ifdef SWAP_TRANSFORM_INV_TRANSFORM
            glm::InverseTransform(glm::inverse(camera->GetViewMatrix()), vsDir, wsDir);
            #else
            glm::Transform(glm::inverse(camera->GetViewMatrix()), vsDir, wsDir);
            #endif
            
            glm::vec3 wsDir3(wsDir);
            wsDir3 += camera->GetEyePos();

            worldMatrix = glm::translate(wsDir3);
        }
#else
        glm::vec3 pos = glm::normalize(-light.m_vector);

        float scale = 30.0f;
        pos *= scale;

        worldMatrix = glm::translate(pos);

        // if it's a view space light
        if (light.m_worldSpaceDirectional == false)
        {
            // should probably consider making a getViewRotationMatrix available (and stored to avoid work)
            glm::matrix viewMatrixRotation = camera->GetViewMatrix();
            glm::matrix_clear_translation(viewMatrixRotation);

            glm::matrix invViewMatrixRotation = glm::inverse(viewMatrixRotation);
            worldMatrix = glm::mul(worldMatrix, invViewMatrixRotation);
        }
#endif
    }

    // output using debug mechanisms
#if 0 // as this is already define guarded, it's better to just render it (or at least, default to rendering it)
    if (light.m_debugRenderflags & Light::DebugRenderFlags_Locator)
#endif
    {
        glm::matrix locatorMatrix;

        if (light.m_isPoint)
            locatorMatrix = glm::scale(glm::vec3(light.m_radius));
        else
            locatorMatrix = glm::identity_matrix();

        locatorMatrix = glm::mul(locatorMatrix, worldMatrix);

        DebugLocator::Queue(locatorMatrix);
    }

    const char* name = light.GetName();
#if 0
    if (strlen(name) && (light.m_debugRenderflags & Light::DebugRenderFlags_Name))
#else
    if (strlen(name))
#endif
    {
        glm::vec4 colour;
        colour.x = light.m_colour.x;
        colour.y = light.m_colour.y;
        colour.z = light.m_colour.z;
        colour.w = 1.0f;

        glm::vec3 pos = worldMatrix[3];
        DebugText::Queue3D(light.GetName(), pos, colour);
    }
}
