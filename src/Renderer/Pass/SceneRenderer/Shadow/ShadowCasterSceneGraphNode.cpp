#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowCasterSceneGraphNode.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowUtil.h"
#include "Renderer/Pass/Utility/DebugGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#ifndef GRAPH_BUILDER_DISABLE_LEGACY
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#endif
#include "Renderer/Scene/SceneFlags.h"
#include "RenderAPI/Core/Camera/Frustum.h"
#include "RenderAPI/Core/DebugUtil/DebugQueue.h"
#include "RenderAPI/Device.h"
#include "System/Log.h"
#include "System/Input.h"

// enable to only capture on startup, or when you press key (helps visualise what we're rendering)
#if defined(ANDROID) || 0
    #define DEBUG_SHADOWS_FREEZE_SCENE_CAMERA
#endif

#ifdef CASCADING_SHADOW_MAPS
constexpr int ExtraSceneRendererFlags = SceneRendererFlags_SetViewPerSubPass;
#else
constexpr int ExtraSceneRendererFlags = 0;
#endif

ShadowCasterSceneGraphNode::ShadowCasterSceneGraphNode(const char* sceneName, GraphBuilder2::Scene scene, DeviceRenderTargetFormat format, int downscale, const char* depthName, const int sceneRendererFlags)
    : SceneGraphNode(sceneName, scene, format, downscale, depthName, sceneRendererFlags | ExtraSceneRendererFlags, 0)
    , m_sceneCamera(nullptr)
    , m_captureCamera(true)
    , m_debugQueue(nullptr)
    , m_queuedOrthoZFar(-1)
{
    m_shadowCallback.m_node = this;

    // beware: this setup is fudged for TERRAIN_TEST, rather than the general case
    // options can be overridden externally via GetShadowConstants()

    m_shadowConstants.m_cpp.cameraLookScale = -10.0f;
    m_shadowConstants.m_cpp.cameraAt = glm::vec3(0, 0, 0);
    m_shadowConstants.m_cpp.orthoXY = 4.0f; // extent
    m_shadowConstants.m_cpp.orthoZNear = 0.01f;
    m_shadowConstants.m_cpp.orthoZFar = 1000.0f; // (you'd think sceneCamera->GetZFar(), but doesn't work out)
    m_shadowConstants.m_cpp.distanceOverride = 0;
    m_shadowConstants.m_cpp.debugCascade = -1;

    m_shadowConstants.m_hlsl.m_shadowBias = 0.005f;
    m_shadowConstants.m_hlsl.m_shadowStrength = 1.0f;
    m_shadowConstants.m_hlsl.m_cascadeDepthBias = 0;// -2.0f;

    //
#if 1
    RegisterFloat("Shadows.cameraLookScale", m_shadowConstants.m_cpp.cameraLookScale, 0);
#else
    RegisterRangedFloat("Shadows.cameraLookScale", m_shadowConstants.m_cpp.cameraLookScale, -100.0f, -0.01f);
#endif

    RegisterRangedFloat("Shadows.orthoXY", m_shadowConstants.m_cpp.orthoXY, 1.0f, 10.0f);
    RegisterFloat("Shadows.orthoZNear", m_shadowConstants.m_cpp.orthoZNear, 0);
    RegisterFloat("Shadows.orthoZFar", m_shadowConstants.m_cpp.orthoZFar, 0);

    for (int i = 0; i < ShadowConstants::NumCascades; ++i)
    {
        char buf[256];
        sprintf_s(buf, "Shadows.cascade%d", i);
        RegisterFloat(buf, m_shadowConstants.m_cpp.cascadeDistances[i], 0);
    }

    m_shadowConstants.m_cpp.cascadeDistances[0] = 2.0f;
    m_shadowConstants.m_cpp.cascadeDistances[1] = 5.0f;
    m_shadowConstants.m_cpp.cascadeDistances[2] = 10.0f;
    m_shadowConstants.m_cpp.cascadeDistances[3] = 20.0f;

    RegisterFloat("Shadows.bias", m_shadowConstants.m_hlsl.m_shadowBias, 0);

    RegisterRangedFloat("Shadows.strength", m_shadowConstants.m_hlsl.m_shadowStrength, 0.0f, 1.0f, 0);
    RegisterRangedFloat("Shadows.cascadeDepthBias", m_shadowConstants.m_hlsl.m_cascadeDepthBias, -5.0f, 5.0f, 0);

#if 1
    RegisterRangedFloat("Shadows.distanceOverride", m_shadowConstants.m_cpp.distanceOverride, -10.0f, 20.0f, 0);
#else
    RegisterFloat("Shadows.distanceOverride", m_shadowConstants.m_cpp.distanceOverride);
#endif

    RegisterRangedInt("Shadows.debugCascade", m_shadowConstants.m_cpp.debugCascade, -1, ShadowConstants::NumCascades - 1);
}

void ShadowCasterSceneGraphNode::InitShadowParams(const bool forceCameraAt, const bool dynamicFrustum)
{
    m_shadowConstants.m_cpp.inited = true;

    m_shadowConstants.m_cpp.forceCameraAt = forceCameraAt;
    m_shadowConstants.m_cpp.useFixedOrthoBounds = !dynamicFrustum;

    // these values are more suitable when using the ShadowUtil::CalculateClipRect() path in ShadowUtil::SetupLightCamera()
    m_shadowConstants.m_cpp.orthoZFar = forceCameraAt ? 200.0f : 20.0f;
    m_shadowConstants.m_hlsl.m_shadowBias = 0.05f;
}

void ShadowCasterSceneGraphNode::OverrideZFar(const float zFar)
{
    m_queuedOrthoZFar = zFar;
}

void ShadowCasterSceneGraphNode::TweakEventRaised(int id)
{
}

bool ShadowCasterSceneGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
#if 1
    if (!WriteColourBuffer)
        m_pipelineStateVariant.m_additionalDefines[ShaderType_Frag].push_back(ShaderDefine("NO_COLOUR_WRITES", "1"));

    bool fixedSize = false;
    #if defined(ANDROID) || 0
    bool fixedSize = true;
    #endif

    GraphBuilder2::Scale outputScale;
    if (fixedSize)
    {
        outputScale = GraphBuilder2::Scale::FromDimensions(2048, 2048);
        m_aspectRatio = 1.0f;
    }
    else
    {
        outputScale = GraphBuilder2::Scale::FromDivisor(m_downscale);
        m_aspectRatio = (float)builderParams.GetDefaultW() / (float)builderParams.GetDefaultH();
    }

    #ifdef CASCADING_SHADOW_MAPS
    const int numShadowPasses = ShadowConstants::NumCascades;
    #else
    const int numShadowPasses = 1;
    #endif

    GraphBuilder2::ResourceHandle hColourOutput = WriteColourBuffer ? builder.CreateColourOutput(GetName(), 1, numShadowPasses, DeviceRenderTargetFormat_DefaultColourTarget, &outputScale) : GraphBuilder2::ResourceHandle::Invalid;
    GraphBuilder2::ResourceHandle hDepthOutput = CreateDepthOutput(builder, builderParams, false, &outputScale, numShadowPasses);

    builder.SetAlias(m_renderGraphScene, GraphBuilder2::SceneOutput::Depth, hDepthOutput);

    for (int i = 0; i < numShadowPasses; i++)
    {
        GraphBuilder2::PassSetup setup;

        if (WriteColourBuffer)
        {
            GraphBuilder2::OutputRef outputRef(hColourOutput, LoadOp::Clear);
            outputRef.m_viewData.m_baseLayer = i;
            setup.AddOutput(outputRef);
        }

        {
            GraphBuilder2::OutputRef outputRef(hDepthOutput, LoadOp::Clear);
            outputRef.m_viewData.m_baseLayer = i;
            setup.AddOutput(outputRef);
        }

        setup.m_callbackID = 0;
        if (!i) // tbh this is a hack
            setup.m_isResult = true;
        setup.m_depthStencil.m_stencilClear = true; // also force depth clear
        setup.m_pipelineStateVariant = &m_pipelineStateVariant;

        char name[64];
        sprintf_s(name, "%s layer %d", GetName(), i);
        builder.AddPass(name, setup);
    }

    return true;
#else
    return false;
#endif
}

#ifndef GRAPH_BUILDER_DISABLE_LEGACY
void ShadowCasterSceneGraphNode::GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups)
{
    if (!WriteColourBuffer)
        m_pipelineStateVariant.m_additionalDefines[ShaderType_Frag].push_back(ShaderDefine("NO_COLOUR_WRITES", "1"));

    float w = templateData.m_width;
    float h = templateData.m_height;
#if !defined(ANDROID)
    w /= m_downscale;
    h /= m_downscale;
#else
    w = h = 2048;
#endif

#ifdef CASCADING_SHADOW_MAPS
    const int numShadowPasses = ShadowConstants::NumCascades;
#else
    const int numShadowPasses = 1;
#endif
    for (int i = 0; i < numShadowPasses; i++)
    {
        char name[64];
        sprintf_s(name, "%s layer %d", GetName(), i);

        GraphBuilder::PassSetup setup(templateData, name);
        if (WriteColourBuffer)
            setup.AddColourOutput(GetName(), BlendMode_None, LoadOp::Clear, DeviceRenderTargetFormat_DefaultColourTarget, nullptr, 1, 0, numShadowPasses, i);
        setup.AddDepthOutput(m_depthName, 1, 0, numShadowPasses, i);
        setup.SetRenderCallback(0);
        if (!i) // tbh this is a hack
            setup.SetIsResult();
        setup.SetStencilClear(true); // also force depth clear
        setup.SetSize(w, h);
        setup.SetPipelineStateVariant(m_pipelineStateVariant);
        passSetups.push_back(setup);
    }

    m_aspectRatio = w / h;
}
#endif

void ShadowCasterSceneGraphNode::Attach_SetOutputTextures(Device* device, const std::vector<Texture*>& outputTextures, const std::vector<MaterialSetup::CustomSamplerSetup>& customSamplerSetups)
{
    SceneGraphNode::Attach_SetOutputTextures(device, outputTextures, customSamplerSetups);

    if (m_shadowCallback.m_attachData.m_textureSampler != nullptr)
        return; // shim since we are called per subpass

    TextureSamplerSetup sampler;
    sampler.m_uAddressing = sampler.m_vAddressing = TextureSamplerSetup::Addressing_Border;
    //sampler.m_border = TextureSamplerSetup::Border_OpaqueWhite;

    Texture* depthTexture = outputTextures[WriteColourBuffer ? 1 : 0];
    device->Shadow_Attach(depthTexture, sampler, m_shadowCallback.m_attachData);

    // force us to render one frame again to ensure we have usable output
    m_captureCamera = true;
}

void ShadowCasterSceneGraphNode::Detach(Device* device)
{
    if (m_shadowCallback.m_attachData.m_textureSampler == nullptr)
        return; // shim since we are called per subpass

    device->Shadow_Detach(m_shadowCallback.m_attachData);
}

// retain some data we'll need during the Render() passes
void ShadowCasterSceneGraphNode::SetupForCascades(Camera* sceneCamera, const Light& light, const glm::vec3* hitPos)
{
    m_sceneCamera = sceneCamera;

    if (Input::Pressed('2'))
        m_captureCamera = true;
    if (m_captureCamera)
    {
        m_shadowCamera = *sceneCamera;
     
        if (m_queuedOrthoZFar > 0)
        {
            m_shadowConstants.m_cpp.orthoZFar = m_queuedOrthoZFar;
            m_queuedOrthoZFar = -1;
        }

        if (hitPos)
            m_hitPos = *hitPos;
    }

    SetEnabled(m_captureCamera);

#ifdef DEBUG_SHADOWS_FREEZE_SCENE_CAMERA
    m_captureCamera = false;
#endif

    m_light = light;
}

void ShadowCasterSceneGraphNode::ReConfigure(const int layer)
{
    if (!layer)
        m_debugQueue->AddSphere(m_hitPos, 1.0f);

    SetupLightCamera(m_shadowCamera, m_light, layer, m_shadowConstants, m_debugQueue, m_lightCamera);
    Configure(m_view, &m_lightCamera, m_scene, m_viewLighting); // note: this corrupts m_camera for subsequent passes, hence us keeping m_sceneCamera

    m_shadowFrameData.m_lightData.m_cascades[layer].m_view = m_lightCamera.GetViewMatrix();
    m_shadowFrameData.m_lightData.m_cascades[layer].m_proj = m_lightCamera.GetProjMatrix();
}

void ShadowCasterSceneGraphNode::Begin(Device* device)
{
#ifdef CASCADING_SHADOW_MAPS
#else
    ReConfigure(0);
#endif

    SceneGraphNode::Begin(device);

    m_shadowFrameData.m_lightData.m_lightIndex = 0;
}

void ShadowCasterSceneGraphNode::RenderSubPass(Device* device, const RenderData& renderData)
{
    ScopedDebugEvent scope(device, GetSceneRenderPassName((SceneRenderPass)SceneRenderPass_Shadow));

#ifdef CASCADING_SHADOW_MAPS
    int layer = renderData.m_outputs[0].m_viewData.m_layerIndex;
    //Log("rendering shadow pass %d\n", layer);

    // set some different cbuffer data depending on the layer
    // this should resemble what we do in DemoApplication with "Camera lightCamera"
    assert(layer < ShadowConstants::NumCascades);
    ReConfigure(layer);
#endif

    // main render call
    RenderScene(device, SceneRenderPass_Shadow);
}

void ShadowCasterSceneGraphNode::End(Device* device)
{
    SceneGraphNode::End(device);

    m_shadowFrameData.m_hlsl = m_shadowConstants.m_hlsl;
}
