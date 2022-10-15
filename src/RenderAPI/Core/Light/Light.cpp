#include "stdafx.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Device.h"
#include "Maths/MiscGLM.h"

// attempt to form a clip rect for the shadowmap which encapsulates the scene camera's view
// - taken from first reply to https://gamedev.stackexchange.com/questions/193929/how-to-move-the-shadow-map-with-the-camera
// - which links to
//   - http://www.lighthouse3d.com/tutorials/view-frustum-culling/geometric-approach-extracting-the-planes/
//   - https://community.khronos.org/t/calculating-tight-ortho-projection-matrix-for-shadow-mapping/105588
static void CalculateClipRectForCamera(const Camera& sceneCamera, const Camera& lightCamera, const ShadowParams::CPP& shadowParams, glm::vec2& xRange, glm::vec2& yRange, glm::vec2& zRange)
{
    // get the worldspace scene camera frustum points
    Camera::CalculateFrustumParams frustumParams;
    frustumParams.useLegacy = true;
    frustumParams.legacyNearClip = shadowParams.orthoZNear;//0.01f;
    frustumParams.legacyFarClip = shadowParams.orthoZFar;//10.0f;

    glm::vec3 frustumPoints[8];
    sceneCamera.CalculateFrustumPoints(frustumPoints, frustumParams); // don't use NDC method, we want to be able to mess with far clip

    const glm::matrix& sceneCameraMatrix = sceneCamera.GetViewMatrix();

    // transform them to the light camera's viewspace
    glm::matrix lightView = lightCamera.GetViewMatrix();
    glm::vec3 frustumToLightView[8];
    for (int i = 0; i < 8; i++)
        if (GetAsyncKeyState(VK_LCONTROL))
            frustumToLightView[i] = glm::transform(frustumPoints[i], lightView);
        else
            frustumToLightView[i] = lightView * glm::vec4(frustumPoints[i], 1.0f);

    // calculate bounding
    glm::vec3 vMin = {  INFINITY,  INFINITY ,  INFINITY };
    glm::vec3 vMax = { -INFINITY, -INFINITY , -INFINITY };
    for (int i = 0; i < 8; ++i)
    {
        vMin.x = std::min(vMin.x, frustumToLightView[i].x);
        vMin.y = std::min(vMin.y, frustumToLightView[i].y);
        vMin.z = std::min(vMin.z, frustumToLightView[i].z);

        vMax.x = std::max(vMax.x, frustumToLightView[i].x);
        vMax.y = std::max(vMax.y, frustumToLightView[i].y);
        vMax.z = std::max(vMax.z, frustumToLightView[i].z);
    }

    xRange[0] = vMin.x;
    xRange[1] = vMax.x;

    yRange[0] = vMin.y;
    yRange[1] = vMax.y;

#if 1 // i don't think flipped z applies to us
    zRange[0] = vMin.z;
    zRange[1] = vMax.z;
#else
    zRange[0] = -vMax.z; 
    zRange[1] = -vMin.z;
#endif
}

void Light::SetupLightCamera(const Camera* sceneCamera, Camera& lightCamera) const
{
    const ShadowParams::CPP& shadowParams = Device::Get()->GetShadowParams().m_cpp;

#if 0 // disable when working with GLOBAL_POS_LIGHT, as it disables shadows anyway
    assert(!m_isPoint); // TODO: handle point light camera setup
#endif

    glm::vec3 cameraPos;
    glm::vec3 dodgyUpVector(0, 1, 0); // TODO:
    if (m_isPoint)
    {
        #if 0 // tie to the scene camera for sanity checking
        cameraPos = sceneCamera->GetEyePos();
        #else // take from light position
        cameraPos = -m_vector * shadowParams.cameraLookScale;
        #endif
    }
    else
    {
        // in some rather peculiar logic i seem to have decided that my lights are in viewspace
        // unless you set m_worldSpaceDirectional, see DeviceLight::Init() for proof
        glm::vec3 worldSpaceLightVector;
        if (m_worldSpaceDirectional)
        {
            // use the vector directly
            worldSpaceLightVector = m_vector;
        }
        else
        {
            // transform viewspace into worldspace
            glm::matrix sceneCameraViewMatrix = sceneCamera->GetViewMatrix();
            glm::matrix_clear_translation(sceneCameraViewMatrix);

            glm::matrix invViewMatrix = glm::inverse(sceneCameraViewMatrix);
            worldSpaceLightVector = glm::transform(m_vector, invViewMatrix);
        }

        // note
        // - doesn't currently handle position lights
        // - look scale is negative, so we don't need an additional negate
        // - the look *at* is hardcoded value 'cameraAt', isn't relative to camera
        cameraPos = worldSpaceLightVector * shadowParams.cameraLookScale;
    }

#if 0 // apparently irrelvant
    glm::vec3 forward = glm::normalize(shadowParams.cameraAt - cameraPos);
    glm::vec3 right = -glm::cross(forward, dodgyUpVector);
    dodgyUpVector = glm::cross(forward, right);
#endif

    glm::vec3 cameraLook = sceneCamera->GetAtPos() - sceneCamera->GetEyePos();
    //lightCamera.LookAt(cameraPos, shadowParams.cameraAt/*sceneCamera->GetAtPos()*/, dodgyUpVector);
    lightCamera.LookAt(sceneCamera->GetEyePos(), sceneCamera->GetEyePos() + m_vector, dodgyUpVector);

    // generate a clip rect from sceneCamera, which we'll then pass to SetOrthographic()
    glm::vec2 xRange, yRange, zRange;
#if 0
    xRange[0] = -shadowParams.orthoXY;
    xRange[1] = shadowParams.orthoXY;
    yRange[0] = -shadowParams.orthoXY;
    yRange[1] = shadowParams.orthoXY;
    zRange[0] = shadowParams.orthoZNear;
    zRange[1] = shadowParams.orthoZFar;
#else
    // ** set orthoZFar = 20.0 for this **

    // does this approach even make sense with an ortho camera? << yeah, that's what he's using
    CalculateClipRectForCamera(*sceneCamera, lightCamera, shadowParams, xRange, yRange, zRange);
#endif

#if 1
    lightCamera.SetOrthographic(xRange, yRange, zRange[0], zRange[1]);
#else // fudgy setup to check my problem isn't with ortho projection (this doesn't use the clip i've carefully calculated :P)
    Camera::PerspectiveVars vars;
    vars.m_fovy = lightCamera.GetFOV();
    vars.m_aspect = lightCamera.GetAspect();
    vars.m_zNear = lightCamera.GetZNear();
    vars.m_zFar = lightCamera.GetZFar();
    lightCamera.SetPerspectiveVars(vars);
#endif
}
