#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/ShadowSceneRendererPass.h"

ShadowSceneRendererRenderPass::ShadowSceneRendererRenderPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const bool hasSkyBox)
    : SceneRendererPass(sceneName, format, downscale, depthName, hasSkyBox, 0)
{
    RegisterFloat("Shadows.cameraLookScale", m_shadowParams.cameraLookScale, 0);
    RegisterRangedFloat("Shadows.orthoXY", m_shadowParams.orthoXY, 1.0f, 10.0f);
    RegisterFloat("Shadows.orthoZNear", m_shadowParams.orthoZNear, 0);
    RegisterFloat("Shadows.orthoZFar", m_shadowParams.orthoZFar, 0);
}

void ShadowSceneRendererRenderPass::TweakEventRaised(int id)
{
    Device::Get()->SetShadowParams(m_shadowParams);
}
