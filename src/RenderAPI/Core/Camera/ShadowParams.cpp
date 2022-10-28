#include "stdafx.h"
#include "RenderAPI/Core/Camera/ShadowParams.h"

ShadowParams::ShadowParams()
{
    m_cpp.cameraLookScale = -100.0f;
    m_cpp.cameraAt = glm::vec3(0, 0, 0);
    m_cpp.orthoXY = 4.0f; // extent
    m_cpp.orthoZNear = 0.01f;
    m_cpp.orthoZFar = 1000.0f; // (you'd think sceneCamera->GetZFar(), but doesn't work out)
    m_cpp.distanceOverride = 0;

    m_hlsl.m_shadowBias = 0.005f;
    m_hlsl.m_shadowStrength = 1.0f;
}
