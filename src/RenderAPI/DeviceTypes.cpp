#include "stdafx.h"
#include "RenderAPI/DeviceTypes.h"

ShadowParams::ShadowParams()
{
    cameraLookScale = -100.0f;
    cameraAt = glm::vec3(0, 0, 0);
    orthoXY = 4.0f; // extent
    orthoZNear = 0.01f;
    orthoZFar = 1000.0f; // (you'd think sceneCamera->GetZFar(), but doesn't work out)
}
