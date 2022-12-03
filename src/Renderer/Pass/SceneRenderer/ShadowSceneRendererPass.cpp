#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/ShadowSceneRendererPass.h"
#include "Renderer/Pass/Utility/DebugPass.h"
#include "Renderer/Scene/SceneFlags.h"
#include "RenderAPI/Core/Camera/Frustum.h"
#include "RenderAPI/Core/DebugUtil/DebugQueue.h"
#include "RenderAPI/Device.h"
#include "System/Log.h"
#include "System/Input.h"

// enable to only capture on startup, or when you press key
#define DEBUG_SHADOWS_FREEZE_SCENE_CAMERA

#ifdef CASCADING_SHADOW_MAPS
constexpr int ExtraSceneRendererFlags = SceneRendererFlags_SetViewPerSubPass;
#else
constexpr int ExtraSceneRendererFlags = 0;
#endif

ShadowSceneRendererRenderPass::ShadowSceneRendererRenderPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const int sceneRendererFlags)
    : SceneRendererPass(sceneName, format, downscale, depthName, nullptr, sceneRendererFlags | ExtraSceneRendererFlags, SceneFlags_IsShadowCastPass)
    , m_sceneCamera(nullptr)
    , m_capureCamera(true)
    , m_debugPass(nullptr)
    , m_debugQueue(nullptr)
{
    m_shadowPassConfig.m_shadowMapName = m_depthName; // TODO: this could probably be read via a callback
    m_shadowPassConfig.m_pass = this;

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
        RegisterFloat(buf, m_shadowParams.m_cpp.cascadeDistances[i], 0);
    }

    m_shadowParams.m_cpp.cascadeDistances[0] = 2.0f;
    m_shadowParams.m_cpp.cascadeDistances[1] = 5.0f;
    m_shadowParams.m_cpp.cascadeDistances[2] = 10.0f;
    m_shadowParams.m_cpp.cascadeDistances[3] = 20.0f;

    RegisterFloat("Shadows.bias", m_shadowParams.m_hlsl.m_shadowBias, 0);

    RegisterRangedFloat("Shadows.strength", m_shadowParams.m_hlsl.m_shadowStrength, 0.0f, 1.0f, 0);
    RegisterRangedFloat("Shadows.cascadeDepthBias", m_shadowParams.m_hlsl.m_cascadeDepthBias, -5.0f, 5.0f, 0);

#if 1
    RegisterRangedFloat("Shadows.distanceOverride", m_shadowParams.m_cpp.distanceOverride, -10.0f, 20.0f, 0);
#else
    RegisterFloat("Shadows.distanceOverride", m_shadowParams.m_cpp.distanceOverride);
#endif

    RegisterInt("Shadows.debugCascade", m_shadowParams.m_cpp.debugCascade);
}

void ShadowSceneRendererRenderPass::InitShadowParams(const bool forceCameraAt, const bool dynamicFrustum)
{
    m_shadowParams.m_cpp.inited = true;

    m_shadowParams.m_cpp.forceCameraAt = forceCameraAt;
    m_shadowParams.m_cpp.useFixedOrthoBounds = !dynamicFrustum;

    // these values are more suitable when using the Frustum::CalculateClipRect() path in Frustum::SetupLightCamera()
    m_shadowParams.m_cpp.orthoZFar = forceCameraAt ? 200.0f : 20.0f;
    m_shadowParams.m_hlsl.m_shadowBias = 0.05f;
}

void ShadowSceneRendererRenderPass::OverrideZFar(const float zFar)
{
    m_shadowParams.m_cpp.orthoZFar = zFar;
}

void ShadowSceneRendererRenderPass::TweakEventRaised(int id)
{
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

void ShadowSceneRendererRenderPass::Attach_SetOutputTextures(Device* device, const std::vector<Texture*>& outputTextures, const std::vector<MaterialSetup::CustomSamplerSetup>& customSamplerSetups)
{
    SceneRendererPass::Attach_SetOutputTextures(device, outputTextures, customSamplerSetups);

    if (m_shadowPassConfig.m_attachData.m_textureSampler != nullptr)
        return; // shim since we are called per subpass

    TextureSamplerSetup sampler;
    sampler.m_uAddressing = sampler.m_vAddressing = TextureSamplerSetup::Addressing_Border;
    //sampler.m_border = TextureSamplerSetup::Border_OpaqueWhite;

    Texture* depthTexture = outputTextures[WriteColourBuffer ? 1 : 0];
    device->ShadowMap_Attach(depthTexture, sampler, m_shadowPassConfig.m_attachData);
}

void ShadowSceneRendererRenderPass::Detach(Device* device)
{
    if (m_shadowPassConfig.m_attachData.m_textureSampler == nullptr)
        return; // shim since we are called per subpass

    device->ShadowMap_Detach(m_shadowPassConfig.m_attachData);
}

// retain some data we'll need during the Render() passes
void ShadowSceneRendererRenderPass::SetupForCascades(Camera* sceneCamera, const Light& light, const glm::vec3* hitPos)
{
    m_sceneCamera = sceneCamera;

    if (Input::Pressed('2'))
        m_capureCamera = true;
    if (m_capureCamera)
    {
        m_shadowCamera = *sceneCamera;
        
        if (hitPos)
            m_hitPos = *hitPos;
    }
#ifdef DEBUG_SHADOWS_FREEZE_SCENE_CAMERA
    m_capureCamera = false;
#endif

    m_light = light;
}

void ShadowSceneRendererRenderPass::ReConfigure(const int layer)
{
    if (!layer)
        m_debugQueue->AddSphere(m_hitPos, 1.0f);

    m_shadowParams.SetupLightCamera(m_shadowCamera, m_light, layer, m_debugQueue, m_lightCamera);
    Configure(m_view, &m_lightCamera, m_scene, m_viewLighting); // note: this corrupts m_camera for subsequent passes, hence us keeping m_sceneCamera

    m_shadowData.m_lightData.m_cascades[layer].m_view = m_lightCamera.GetViewMatrix();
    m_shadowData.m_lightData.m_cascades[layer].m_proj = m_lightCamera.GetProjMatrix();
#if 0
    if (layer == 0)
    {
        m_debugPass->SetShadowCameraMatrix(glm::inverse(m_lightCamera.GetViewMatrix()));
        m_debugPassCamera = m_lightCamera;
        m_debugPass->SetLightCamera(&m_debugPassCamera);
    }
#endif
}

void ShadowSceneRendererRenderPass::Begin(Device* device)
{
#ifdef CASCADING_SHADOW_MAPS
#else
    ReConfigure(0);
#endif

    SceneRendererPass::Begin(device);

    m_shadowData.m_lightData.m_lightIndex = 0;
}

void ShadowSceneRendererRenderPass::Render(Device* device, const RenderData& renderData)
{
    ScopedDebugEvent scope(device, GetSceneRenderPassName((SceneRenderPass)SceneRenderPass_Shadow));

#ifdef CASCADING_SHADOW_MAPS
    int layer = renderData.m_outputs[0].m_viewData.m_layerIndex;
    //Log("rendering shadow pass %d\n", layer);

    // set some different cbuffer data depending on the layer
    // this should resemble what we do in DemoApplication with "Camera lightCamera"
    assert(layer < ShadowParams::NumCascades);
    ReConfigure(layer);
#endif

    // main render call
    RenderScene(device, SceneRenderPass_Shadow);
}

void ShadowSceneRendererRenderPass::End(Device* device)
{
    SceneRendererPass::End(device);

    m_shadowData.m_hlsl = m_shadowParams.m_hlsl;
}

//
//
//

void ShadowPassConfig::Apply(Pass::SubPassSetup& shadowReceiverSubPassSetup, PipelineStateVariant& variant)
{
    // explicitly adding a pass input will ensure the image has been transitioned properly by PassChain
    // note: no custom sampler, the one from ShadowSceneRendererPass is used
    shadowReceiverSubPassSetup.AddFragDepthPassInput("g_shadowTexture", m_shadowMapName, true);

    // i'd like to get rid of this, but we'll keep it for now, at least it's in common code
    shadowReceiverSubPassSetup.SetShadowPassConfig(this);

    variant.m_additionalDefines[ShaderType_Frag].push_back(ShaderDefine("USE_SHADOWS", "1"));
    #ifdef CASCADING_SHADOW_MAPS
    variant.m_additionalDefines[ShaderType_Frag].push_back(ShaderDefine("CASCADING_SHADOW_MAPS", "1"));
    #endif
}

const ShadowData::CascadeData* ShadowPassConfig::GetCascadeData(int lightIndex)
{
    const ShadowData* shadowData = &m_pass->m_shadowData;

    if (shadowData->m_lightData.m_lightIndex == lightIndex)
        return shadowData->m_lightData.m_cascades;

    return nullptr;
}

const ShadowParams::HLSL* ShadowPassConfig::GetGlobals()
{
    return &m_pass->m_shadowParams.m_hlsl;
}

void ShadowPassConfig::BeginMainPass(Device* device)
{
    // TODO: something with the lights
    // similar to what we do with SetShadowData() above
    device->SetShadowCallback(this);
}

void ShadowPassConfig::BeginSubPass(Device* device)
{
    // primarily exists due to current sequencing; 
    // the SubPass calls Device::BeginPass() which calls DX11Globals::ClearShaderResources()
    device->Shadow_BeginReceive(m_attachData);
}

void ShadowPassConfig::EndSubPass(Device* device)
{
    device->Shadow_EndReceive(m_attachData);
}

void ShadowPassConfig::EndMainPass(Device* device)
{
    device->SetShadowCallback(nullptr);
}
