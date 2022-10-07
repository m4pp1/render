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
}

void ShadowSceneRendererRenderPass::TweakEventRaised(int id)
{
    Device::Get()->SetShadowParams(m_shadowParams);
}
