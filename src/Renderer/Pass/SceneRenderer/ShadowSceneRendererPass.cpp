#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/ShadowSceneRendererPass.h"
#include "Renderer/Pass/Utility/DebugPass.h"
#include "Renderer/Scene/SceneFlags.h"
#include "RenderAPI/Core/Camera/Frustum.h"
#include "RenderAPI/Device.h"
#include "System/Log.h"

ShadowSceneRendererRenderPass::ShadowSceneRendererRenderPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const int sceneRendererFlags)
    : SceneRendererPass(sceneName, format, downscale, depthName, sceneRendererFlags, 0)
    , m_sceneCamera(nullptr)
{
#if 1
    RegisterFloat("Shadows.cameraLookScale", m_shadowParams.m_cpp.cameraLookScale, 0);
#else
    RegisterRangedFloat("Shadows.cameraLookScale", m_shadowParams.m_cpp.cameraLookScale, -100.0f, -0.01f);
#endif

    RegisterRangedFloat("Shadows.orthoXY", m_shadowParams.m_cpp.orthoXY, 1.0f, 10.0f);
    RegisterFloat("Shadows.orthoZNear", m_shadowParams.m_cpp.orthoZNear, 0);
    RegisterFloat("Shadows.orthoZFar", m_shadowParams.m_cpp.orthoZFar, 0);

    for (int i = 0; i < ShadowParams::NumCascades; ++i)
    {
        char buf[256];
        sprintf_s(buf, "Shadows.cascade%d", i);
        RegisterFloat(buf, m_shadowParams.m_hlsl.cascadeDistances[i], 0);
    }

#if 1
    m_shadowParams.m_hlsl.cascadeDistances[0] = 2.0f;
    m_shadowParams.m_hlsl.cascadeDistances[1] = 5.0f;
    m_shadowParams.m_hlsl.cascadeDistances[2] = 10.0f;
    m_shadowParams.m_hlsl.cascadeDistances[3] = 20.0f;
#else
    m_shadowParams.m_hlsl.cascadeDistances[0] = 9.0f;
    m_shadowParams.m_hlsl.cascadeDistances[1] = 10.0f;
    m_shadowParams.m_hlsl.cascadeDistances[2] = 11.0f;
    m_shadowParams.m_hlsl.cascadeDistances[3] = 12.0f;
#endif

    RegisterFloat("Shadows.bias", m_shadowParams.m_hlsl.m_shadowBias, 0);

    RegisterRangedFloat("Shadows.strength", m_shadowParams.m_hlsl.m_shadowStrength, 0.0f, 1.0f, 0);

#if 1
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

void ShadowSceneRendererRenderPass::GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
{
    if (!WriteColourBuffer)
        m_pipelineStateVariant.m_additionalDefines[ShaderType_Frag].push_back(ShaderDefine("NO_COLOUR_WRITES", "1"));

#ifdef CASCADING_SHADOW_MAPS
    const int numShadowPasses = ShadowParams::NumCascades;
#else
    const int numShadowPasses = 1;
#endif
    for (int i = 0; i < numShadowPasses; i++)
    {
        char name[64];
        sprintf_s(name, "%s layer %d", GetName(), i);

        SubPassSetup setup(templateData, name);
        if (WriteColourBuffer)
            setup.AddColourOutput(GetName(), BlendMode_None, LoadOp_Clear, DeviceRenderTargetFormat_DefaultColourTarget, nullptr, 1, 0, numShadowPasses, i);
        setup.AddDepthOutput(m_depthName, 1, 0, numShadowPasses, i);
        setup.SetRenderCallback(0);
        if (!i) // tbh this is a hack
            setup.SetIsResult();
        setup.SetStencilClear(true); // also force depth clear
        setup.ReduceSize(m_downscale);
        setup.SetPipelineStateVariant(m_pipelineStateVariant);
        subPassSetups.push_back(setup);
    }
}

// retain some data we'll need during the Render() passes
void ShadowSceneRendererRenderPass::SetupForCascades(Camera* sceneCamera, const Light& light)
{
    m_sceneCamera = sceneCamera;
    m_light = light;
}

void ShadowSceneRendererRenderPass::ReConfigure(const int layer)
{
    ShadowParams shadowParams = Device::Get()->GetShadowParams();
    shadowParams.SetupLightCamera(*m_sceneCamera, m_light, layer, m_lightCamera);
    Configure(m_view, &m_lightCamera, m_scene, m_viewLighting); // note: this corrupts m_camera for subsequent passes, hence us keeping m_sceneCamera

    if (layer == 0)
    {
        m_debugPass->SetShadowCameraMatrix(glm::inverse(m_lightCamera.GetViewMatrix()));
        m_debugPassCamera = m_lightCamera;
        m_debugPass->SetLightCamera(&m_debugPassCamera);
    }
}

void ShadowSceneRendererRenderPass::Begin(Device* device)
{
#ifdef CASCADING_SHADOW_MAPS
    // empty. crummy way to avoid baseclass stuff being called. TODO: some kind of flag
#else
    ReConfigure(0);

    SceneRendererPass::Begin(device);
#endif
}

// TODO: support viewing multi-layer textures
void ShadowSceneRendererRenderPass::Render(Device* device, const RenderData& renderData)
{
    ScopedDebugEvent scope(device, GetSceneRenderPassName((SceneRenderPass)SceneRenderPass_Shadow));

#ifdef CASCADING_SHADOW_MAPS
    int layer = renderData.m_outputs[0].m_viewData.m_layerIndex;
    //Log("rendering shadow pass %d\n", layer);

    // set some different cbuffer data depending on the layer
    // this should resemble what we do in DemoApplication with "Camera lightCamera"
    ShadowParams shadowParams = Device::Get()->GetShadowParams();
    assert(layer < ShadowParams::NumCascades);

    ReConfigure(layer);

    // dupe of SceneRendererPass::Begin(), normally this would only be called by the pass
    // but since i'm doing the shadows in subpasses, we need to do it more frequently
    // TODO: move somewhere common
    bool runInitables = (m_sceneRendererFlags & SceneRendererFlags_RunInitables) != 0;
    m_view->RenderBegin(device, *m_scene, m_camera, &m_viewLighting, m_sceneFlags | SceneFlags_IsShadowCastPass, runInitables);
#endif

    // main render call
    RenderScene(device, SceneRenderPass_Shadow);

#ifdef CASCADING_SHADOW_MAPS
    // dupe of SceneRenderPass::End()
    m_view->RenderEnd(device, *m_scene);
#endif
}

void ShadowSceneRendererRenderPass::End(Device* device)
{
#ifdef CASCADING_SHADOW_MAPS
    // empty. crummy way to avoid baseclass stuff being called. TODO: some kind of flag
#else
    SceneRendererPass::End(device);
#endif
}
