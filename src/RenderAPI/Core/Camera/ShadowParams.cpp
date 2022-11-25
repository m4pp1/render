#include "stdafx.h"
#include "RenderAPI/Core/Camera/ShadowParams.h"
#include "RenderAPI/Core/Camera/Frustum.h"

ShadowParams::ShadowParams()
{
    m_cpp.cameraLookScale = -100.0f;
    m_cpp.cameraAt = glm::vec3(0, 0, 0);
    m_cpp.orthoXY = 4.0f; // extent
    m_cpp.orthoZNear = 0.01f;
    m_cpp.orthoZFar = 1000.0f; // (you'd think sceneCamera->GetZFar(), but doesn't work out)
    m_cpp.distanceOverride = 0;

    m_cpp.distanceOverride = 20.0f; // #TERRIBLE_FAR_CLIP_HACK

    m_hlsl.m_shadowBias = 0.005f;
    m_hlsl.m_shadowStrength = 1.0f;
    m_hlsl.m_cascadeDepthBias = -2.0f;
}

void ShadowParams::SetupLightCamera(const Camera& sceneCamera, const Light& light, const int cascade, DebugQueue* debugQueue, Camera& outLightCamera)
{
    ShadowParams data(*this);

#ifdef CASCADING_SHADOW_MAPS
    //if (data.m_cpp.useFixedOrthoBounds)
    //    data.m_cpp.orthoXY = data.m_hlsl.cascadeDistances[cascade]; // not really what the values were intended for, but it's something. useFixedOrthoBounds check elsewhere is correct.
    //else
        data.m_cpp.orthoZFar = data.m_hlsl.cascadeDistances[cascade];
#endif

    Frustum::SetupLightCamera(sceneCamera, light, data, outLightCamera, cascade, debugQueue);
}
