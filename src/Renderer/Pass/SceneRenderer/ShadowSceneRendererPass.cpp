#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/ShadowSceneRendererPass.h"

ShadowSceneRendererRenderPass::ShadowSceneRendererRenderPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const int sceneRendererFlags)
    : SceneRendererPass(sceneName, format, downscale, depthName, sceneRendererFlags, 0)
    , m_inited(false)
{
    RegisterFloat("Shadows.cameraLookScale", m_shadowParams.m_cpp.cameraLookScale, 0);
    RegisterRangedFloat("Shadows.orthoXY", m_shadowParams.m_cpp.orthoXY, 1.0f, 10.0f);
    RegisterFloat("Shadows.orthoZNear", m_shadowParams.m_cpp.orthoZNear, 0);
    RegisterFloat("Shadows.orthoZFar", m_shadowParams.m_cpp.orthoZFar, 0);
    RegisterBool("Shadows.castForFarPlane", m_shadowParams.m_cpp.castForFarPlane);

    RegisterFloat("Shadows.bias", m_shadowParams.m_hlsl.m_shadowBias, 0);

    RegisterRangedFloat("Shadows.strength", m_shadowParams.m_hlsl.m_shadowStrength, 0.0f, 1.0f, 0);
}

void ShadowSceneRendererRenderPass::InitShadowParams(const bool forceCameraAt, const bool dynamicFrustum, const bool castForFarPlane)
{
    m_inited = true;

    m_shadowParams.m_cpp.forceCameraAt = forceCameraAt;
    m_shadowParams.m_cpp.useFixedOrthoBounds = !dynamicFrustum;
    m_shadowParams.m_cpp.castForFarPlane = castForFarPlane;

    // these values are more suitable when using the Frustum::CalculateClipRect() path in Light::SetupLightCamera()
    m_shadowParams.m_cpp.orthoZFar = forceCameraAt ? 200.0f : 20.0f;
    m_shadowParams.m_hlsl.m_shadowBias = 0.05f;

    UpdateShadowParams();
}

// TODO: name should imply Is()-ness, eg. Should
bool ShadowSceneRendererRenderPass::CastForZFar()
{
    assert(m_inited);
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
