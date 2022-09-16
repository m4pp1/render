#include "stdafx.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Core/Camera/Camera.h"

void Light::SetupLightCamera(const Camera* sceneCamera, Camera& lightCamera) const
{
    assert(!m_isPoint); // TODO: handle point light camera setup

    lightCamera.LookAt(m_vector * -10.0f, glm::vec3(0, 0, 0), glm::vec3(0, 1, 0)); // TODO: less dodgy up vector
    lightCamera.SetOrthographic(sceneCamera->GetZNear(), sceneCamera->GetZFar());
}
