#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/ShadowSceneRendererPass.h"

ShadowSceneRendererRenderPass::ShadowSceneRendererRenderPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const int sceneRendererFlags)
    : SceneRendererPass(sceneName, format, downscale, depthName, sceneRendererFlags, 0)
{
    RegisterFloat("Shadows.cameraLookScale", m_shadowParams.m_cpp.cameraLookScale, 0);
    RegisterRangedFloat("Shadows.orthoXY", m_shadowParams.m_cpp.orthoXY, 1.0f, 10.0f);
    RegisterFloat("Shadows.orthoZNear", m_shadowParams.m_cpp.orthoZNear, 0);
    RegisterFloat("Shadows.orthoZFar", m_shadowParams.m_cpp.orthoZFar, 0);

    RegisterFloat("Shadows.bias", m_shadowParams.m_hlsl.m_shadowBias, 0);

    RegisterRangedFloat("Shadows.strength", m_shadowParams.m_hlsl.m_shadowStrength, 0.0f, 1.0f, 0);

#if 0
    RegisterRangedFloat("Shadows.distanceOverride", m_shadowParams.m_cpp.distanceOverride, 0.0f, 20.0f, 0);
#else
    RegisterFloat("Shadows.distanceOverride", m_shadowParams.m_cpp.distanceOverride);
#endif
}

void ShadowSceneRendererRenderPass::InitShadowParams(const bool forceCameraAt, const bool dynamicFrustum)
{
    m_shadowParams.m_cpp.inited = true;

    m_shadowParams.m_cpp.forceCameraAt = forceCameraAt;
    m_shadowParams.m_cpp.useFixedOrthoBounds = !dynamicFrustum;

    // these values are more suitable when using the Frustum::CalculateClipRect() path in Frustum::SetupLightCamera()
    m_shadowParams.m_cpp.orthoZFar = forceCameraAt ? 200.0f : 20.0f;
    m_shadowParams.m_hlsl.m_shadowBias = 0.05f;

    UpdateShadowParams();
}

void ShadowSceneRendererRenderPass::OverrideZFar(const float zFar)
{
    m_shadowParams.m_cpp.orthoZFar = zFar;
    UpdateShadowParams();
}

void ShadowSceneRendererRenderPass::TweakEventRaised(int id)
{
    UpdateShadowParams();
}

void ShadowSceneRendererRenderPass::UpdateShadowParams()
{
    Device::Get()->SetShadowParams(m_shadowParams);
}
