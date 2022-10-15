#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/ShadowSceneRendererPass.h"

ShadowSceneRendererRenderPass::ShadowSceneRendererRenderPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const int sceneRendererFlags)
    : SceneRendererPass(sceneName, format, downscale, depthName, sceneRendererFlags, 0)
{
    RegisterFloat("Shadows.cameraLookScale", m_shadowParams.m_cpp.cameraLookScale, 0);
    RegisterRangedFloat("Shadows.orthoXY", m_shadowParams.m_cpp.orthoXY, 1.0f, 10.0f);
    RegisterFloat("Shadows.orthoZNear", m_shadowParams.m_cpp.orthoZNear, 0);
    RegisterFloat("Shadows.orthoZFar", m_shadowParams.m_cpp.orthoZFar, 0);
    RegisterBool("Shadows.castForFarPlane", m_shadowParams.m_cpp.castForFarPlane);

    RegisterFloat("Shadows.bias", m_shadowParams.m_hlsl.m_shadowBias, 0);

    RegisterRangedFloat("Shadows.strength", m_shadowParams.m_hlsl.m_shadowStrength, 0.0f, 1.0f, 0);

    m_shadowParams.m_cpp.castForFarPlane = true;

    // these values are more suitable when using the CalculateClipRectForCamera() path in Light::SetupLightCamera()
    m_shadowParams.m_cpp.orthoZFar = 20.0f;
    m_shadowParams.m_hlsl.m_shadowBias = 0.05f;
}

bool ShadowSceneRendererRenderPass::CastForZFar()
{
    return m_shadowParams.m_cpp.castForFarPlane;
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
