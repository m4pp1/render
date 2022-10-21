#include "stdafx.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Core/Camera/Frustum.h"
#include "RenderAPI/Device.h"
#include "Maths/MiscGLM.h"

// possibly some of this could move to Camera or Frustum
// but ideally we'd retain (fixed?) parts of the worldSpaceLightVector code, otherwise the code spills everywhere. 
// possibly even a static, taking vector and bool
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

    assert(shadowParams.inited);

    glm::vec3 cameraLook = sceneCamera->GetAtPos() - sceneCamera->GetEyePos();
    if (shadowParams.forceCameraAt)
        lightCamera.LookAt(cameraPos, shadowParams.cameraAt/*sceneCamera->GetAtPos()*/, dodgyUpVector);
    else
        lightCamera.LookAt(sceneCamera->GetEyePos(), sceneCamera->GetEyePos() + m_vector, dodgyUpVector);

    // generate a clip rect from sceneCamera, which we'll then pass to SetOrthographic()
    Frustum::ClipRange clipRange;
    if (shadowParams.useFixedOrthoBounds)
    {
        clipRange.xRange = glm::vec2(-shadowParams.orthoXY, shadowParams.orthoXY);
        clipRange.yRange = glm::vec2(-shadowParams.orthoXY, shadowParams.orthoXY);
        clipRange.zRange = glm::vec2(shadowParams.orthoZNear, shadowParams.orthoZFar);
    }
    else
    {
        // ** set orthoZFar = 20.0 for this **
        Frustum::CalculateClipRect(*sceneCamera, lightCamera, shadowParams.orthoZNear, shadowParams.orthoZFar, clipRange);
    }

#if 1
    lightCamera.SetOrthographic(clipRange.xRange, clipRange.yRange, clipRange.zRange[0], clipRange.zRange[1]);
#else // fudgy setup to check my problem isn't with ortho projection (this doesn't use the clip i've carefully calculated :P)
    Camera::PerspectiveVars vars;
    vars.m_fovy = lightCamera.GetFOV();
    vars.m_aspect = lightCamera.GetAspect();
    vars.m_zNear = lightCamera.GetZNear();
    vars.m_zFar = lightCamera.GetZFar();
    lightCamera.SetPerspectiveVars(vars);
#endif
}
