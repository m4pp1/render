#include "stdafx.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Device.h"

void Light::SetupLightCamera(const Camera* sceneCamera, Camera& lightCamera) const
{
    const ShadowParams::CPP& shadowParams = Device::Get()->GetShadowParams().m_cpp;

    assert(!m_isPoint); // TODO: handle point light camera setup
    lightCamera.LookAt(m_vector * shadowParams.cameraLookScale, shadowParams.cameraAt, glm::vec3(0, 1, 0)); // TODO: less dodgy up vector
    lightCamera.SetOrthographic(shadowParams.orthoXY, shadowParams.orthoZNear, shadowParams.orthoZFar);
}
