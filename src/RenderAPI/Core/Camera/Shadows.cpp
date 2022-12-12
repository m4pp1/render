#include "stdafx.h"
#include "RenderAPI/Core/Camera/Shadows.h"
#include "RenderAPI/Core/Camera/Frustum.h"

ShadowConstants::ShadowConstants()
{
    m_cpp.cameraLookScale = -100.0f;
    m_cpp.cameraAt = glm::vec3(0, 0, 0);
    m_cpp.orthoXY = 4.0f; // extent
    m_cpp.orthoZNear = 0.01f;
    m_cpp.orthoZFar = 1000.0f; // (you'd think sceneCamera->GetZFar(), but doesn't work out)
    m_cpp.distanceOverride = 0;
    m_cpp.debugCascade = -1;

    m_cpp.distanceOverride = 20.0f; // #TERRIBLE_FAR_CLIP_HACK

    m_hlsl.m_shadowBias = 0.005f;
    m_hlsl.m_shadowStrength = 1.0f;
    m_hlsl.m_cascadeDepthBias = 0;// -2.0f;
}

void ShadowConstants::SetupLightCamera(const Camera& sceneCamera, const Light& light, const int cascade, DebugQueue* debugQueue, Camera& outLightCamera)
{
#if 1
    ShadowConstants data(*this);

#ifdef CASCADING_SHADOW_MAPS
    //if (data.m_cpp.useFixedOrthoBounds)
    //    data.m_cpp.orthoXY = data.m_hlsl.cascadeDistances[cascade]; // not really what the values were intended for, but it's something. useFixedOrthoBounds check elsewhere is correct.
    //else
        data.m_cpp.orthoZFar = data.m_cpp.cascadeDistances[cascade];
#endif

#if 0 // for a worldspace light, the position and vector aren't used anyway
    // scene camera will be a camera at the hit position
    // then back up by per-cascade distance
    ShadowConstants dummyParams(*this);
    dummyParams.m_cpp.forceCameraAt = true;
    dummyParams.m_cpp.cameraAt = hitPos;

    Camera dummyCamera;
    dummyCamera.LookAt(sceneCamera.GetAtPos(), hitPos, glm::vec3(0,1,0));
    
    /*data*/dummyParams.m_cpp.cameraLookScale = data.m_hlsl.cascadeDistances[cascade];
    
    Frustum::SetupLightCamera(dummyCamera, light, hitPos, dummyParams, outLightCamera, cascade, debugQueue);
#else
    Frustum::SetupLightCamera(sceneCamera, light, data, outLightCamera, cascade, debugQueue);
#endif

#else // pass 'this' directly. we don't need to adjust orthoZFar any more, plus we can then write distances
    Frustum::SetupLightCamera(sceneCamera, light, hitPos, *this, outLightCamera, cascade, debugQueue);
#endif

    // copy cascade distances from cpp to hlsl
    // several implementations transform these to values to 'eye space' versions, which just seems to reduce them slightly.
    // likely i'm missing something here
    // for now, just copy them so if we need to do something to them later, we can
    for (int i = 0; i < NumCascades; ++i)
        m_hlsl.m_cascadeDistances[i] = data.m_cpp.cascadeDistances[i];

    m_hlsl.m_frozenViewMatrix = sceneCamera.GetViewMatrix();
}

//
//
//

const ShadowFameData::CascadeData* ShadowFameData::GetCascadeData(int lightIndex) const
{
    if (m_lightData.m_lightIndex == lightIndex)
        return m_lightData.m_cascades;

    return nullptr;
}
