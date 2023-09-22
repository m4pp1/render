// Deferred rendering is preferable to Forward rendering when we a have a significant number of lights.
// the rationale is much of the lighting from forward rendering pixel shader cost is redundant as objects occlude one another,
// so instead we render all the geometry to Multiple Render Targets (aka a GBuffer): diffuse, specular and normal.
// then run fragment shaders over those buffers to light each pixel in the final image (ie. each final pixel on the screen is only ever lit once).
// note: transparency must be handled separately and uses classic forward rendering.

#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/MainPass/DeferredSceneGraphNode.h"
#include "Renderer/Pass/SceneRenderer/MainPass/DeferredLighting/CommonLighting.h"
#include "RenderAPI/Device.h"
#include "Renderer/View/ViewLighting.h"
#include "Renderer/Scene/SceneFlags.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#ifndef GRAPH_BUILDER_DISABLE_LEGACY
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#endif

enum GBufferNormals
{
    GBufferNormals_Float,                   // original note was: specular highlights pixelated without this (TODO: fix for ASSAO)
    GBufferNormals_XY_U16_ReconstructZ,     // tolerable precision. saves bandwidth, costs alu
    GBufferNormals_U8,                      // low precision
};

// we don't need this on, but it's clearer in rdoc if it is
constexpr bool DebugClearGBuffer = true;

constexpr GBufferNormals gGBufferNormals = GBufferNormals_U8;
constexpr bool gU8Specular = true; // else float

// debug: write positions to their own buffer (purely for testing)
const bool DebugWritePosBuffer = false; // TODO: this will fail when building the reflection variant as nothing has set the pipeline stack

// TODO: default clear colour is silly :P
const glm::vec4 VelocityClearColour(0, 0, 0, 0);

DeferredSceneGraphNode::DeferredSceneGraphNode(
    const char* sceneName, GraphBuilder2::Scene scene,
    DeviceRenderTargetFormat format, int downscale, const char* depthName, ShadowCallback* shadowCallback,
    const int sceneRendererFlags,
    const DeferredLightingType deferredLightingType,
    const VelocityFormat velocityFormat)
    : ShadowReceiverSceneGraphNode(sceneName, scene, format, downscale, depthName, shadowCallback, sceneRendererFlags, SceneFlags_IsDeferredPass)
    , m_shadowCallback(shadowCallback)
    , m_tiledLighting(sceneName)
    , m_stencilLighting()
    , m_deferredLightingType(deferredLightingType)
    , m_velocityFormat(velocityFormat)
    , m_velocityRenderTargetFormat((m_velocityFormat == VelocityFormat_U8) ? DeviceRenderTargetFormat_RG_U8_Linear : DeviceRenderTargetFormat_RG_U16_Float)
    , m_writeVelocity(velocityFormat != VelocityFormat_None)
    , m_writeVelocityInSkyBox(m_writeVelocity && true)
{
    char bufferName[256];

    sprintf(bufferName, "%s-diffuse", sceneName);
    m_diffuseName = bufferName;

    sprintf(bufferName, "%s-specular", sceneName);
    m_specularName = bufferName;

    sprintf(bufferName, "%s-normal", sceneName);
    m_normalName = bufferName;

    if (DebugWritePosBuffer)
    {
        sprintf(bufferName, "%s-pos", sceneName);
        m_positionName = bufferName;
    }

    sprintf(bufferName, "%s-lit", sceneName);
    m_outputName = bufferName;

    sprintf(bufferName, "%s-velocity", sceneName);
    m_velocityName = bufferName;

    ShaderDefineVector genericDefines;
    AddShaderDefineToVector(genericDefines, "DEFERRED_LIGHTING", "1");
    if (DebugWritePosBuffer)
        AddShaderDefineToVector(genericDefines, "DEFERRED_LIGHTING_DEBUG_POS_BUFFER", "1");
    if (gGBufferNormals == GBufferNormals_XY_U16_ReconstructZ)
        AddShaderDefineToVector(genericDefines, "DEFERRED_LIGHTING_SLIM_GBUFFER", "1");
    else if (gGBufferNormals == GBufferNormals_Float)
        AddShaderDefineToVector(genericDefines, "DEFERRED_LIGHTING_FLOAT_NORMALS", "1");

    if (m_writeVelocity)
        AddShaderDefineToVector(genericDefines, "VELOCITY", "1");
    if (m_velocityFormat == VelocityFormat_U8)
        AddShaderDefineToVector(genericDefines, "VELOCITY_U8", "1");

    m_stencilWritePipelineStateVariant.m_setStencilWrite = true;

    // techincally we only need "VELOCITY" in the vert defines
    m_mainPassPipelineStateVariant.m_additionalDefines[ShaderType_Vert] = genericDefines;
    m_mainPassPipelineStateVariant.m_additionalDefines[ShaderType_Frag] = genericDefines;
    m_applyPassPipelineStateVariant.m_additionalDefines[ShaderType_Vert] = genericDefines;
    m_applyPassPipelineStateVariant.m_additionalDefines[ShaderType_Frag] = genericDefines;

    // a bit experimental: write velocity from skybox renderer too
    // taa kinda needs this so we have non-zero values in the background
    ShaderDefineVector skyboxDefines;
    if (m_writeVelocityInSkyBox)
        AddShaderDefineToVector(skyboxDefines, "VELOCITY", "1");
    if (m_velocityFormat == VelocityFormat_U8)
        AddShaderDefineToVector(skyboxDefines, "VELOCITY_U8", "1");
    m_skyboxPipelineStateVariant.m_additionalDefines[ShaderType_Vert] = skyboxDefines;
    m_skyboxPipelineStateVariant.m_additionalDefines[ShaderType_Frag] = skyboxDefines;
}

DeferredSceneGraphNode::~DeferredSceneGraphNode()
{
}

#ifndef GRAPH_BUILDER_DISABLE_LEGACY
void DeferredSceneGraphNode::SetupGenericOutputPass(GraphBuilder::PassSetup& passSetup, const LoadOp loadOp) const
{
    DeviceRenderTargetFormat normalsFormat;
    if (gGBufferNormals == GBufferNormals_XY_U16_ReconstructZ)
        normalsFormat = DeviceRenderTargetFormat_RG_U16_Float;
    else if (gGBufferNormals == GBufferNormals_Float)
        normalsFormat = DeviceRenderTargetFormat_DefaultColourTarget;
    else
        normalsFormat = DeviceRenderTargetFormat_ARGB_U8_Linear;

    DeviceRenderTargetFormat specularFormat = DeviceRenderTargetFormat_DefaultColourTarget;
    if (gU8Specular)
        specularFormat = DeviceRenderTargetFormat_ARGB_U8_Linear;

    passSetup.AddColourOutput(m_diffuseName.c_str(), BlendMode_None, loadOp);
    passSetup.AddColourOutput(m_specularName.c_str(), BlendMode_None, loadOp, specularFormat);
    passSetup.AddColourOutput(m_normalName.c_str(), BlendMode_None, loadOp, normalsFormat);
    if (DebugWritePosBuffer)
        passSetup.AddColourOutput(m_positionName.c_str());
    if (m_writeVelocity)
    {
        LoadOp velocityLoadOp = m_writeVelocityInSkyBox ? LoadOp::Load : loadOp;
        passSetup.AddColourOutput(m_velocityName.c_str(), BlendMode_None, velocityLoadOp, m_velocityRenderTargetFormat, &VelocityClearColour);
    }
    passSetup.AddDepthOutput((m_depthName == SceneGraphNode::DefaultDepthTarget) ? GraphBuilder::PassSetup::AttachmentNameDepth : m_depthName);
    passSetup.ReduceSize(m_downscale);
}
#endif

bool DeferredSceneGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
#if 1
    // GatherPassSetups()
    m_data.m_applyPassPipelineStateVariant = &m_applyPassPipelineStateVariant;
    m_data.m_debugWritePosBuffer = DebugWritePosBuffer;
    m_data.m_shadowCallback = m_shadowCallback;

    #if 0 // these are hopefully redundant
    m_data.m_diffuseName = m_diffuseName.c_str();
    m_data.m_specularName = m_specularName.c_str();
    m_data.m_normalName = m_normalName.c_str();
    m_data.m_depthName = m_depthName;
    m_data.m_outputName = m_outputName.c_str();
    #endif

    //
    DeviceRenderTargetFormat normalsFormat;
    if (gGBufferNormals == GBufferNormals_XY_U16_ReconstructZ)
        normalsFormat = DeviceRenderTargetFormat_RG_U16_Float;
    else if (gGBufferNormals == GBufferNormals_Float)
        normalsFormat = DeviceRenderTargetFormat_DefaultColourTarget;
    else
        normalsFormat = DeviceRenderTargetFormat_ARGB_U8_Linear;

    DeviceRenderTargetFormat specularFormat = gU8Specular ? DeviceRenderTargetFormat_ARGB_U8_Linear : DeviceRenderTargetFormat_DefaultColourTarget;

    GraphBuilder2::Scale outputScale = GraphBuilder2::Scale::FromDivisor(m_downscale);///
    if (m_depthName != SceneGraphNode::DefaultDepthTarget)
        m_data.m_hDepth = builder.CreateDepthOutput(m_depthName, 1, 1); // path hasn't been tested yet, as the only scene to specify a non-default depth target is the (forward) reflection scene
    else
        m_data.m_hDepth = builderParams.GetDepth();
    m_data.m_hOutput = builder.CreateColourOutput(m_outputName.c_str(), 1, 1, DeviceRenderTargetFormat_DefaultColourTarget, &outputScale); // not written until lighting resolve

    m_data.m_hDiffuse = builder.CreateColourOutput(m_diffuseName.c_str(), 1, 1, DeviceRenderTargetFormat_DefaultColourTarget, &outputScale);
    m_data.m_hSpecular = builder.CreateColourOutput(m_specularName.c_str(), 1, 1, specularFormat, &outputScale);
    m_data.m_hNormal = builder.CreateColourOutput(m_normalName.c_str(), 1, 1, normalsFormat, &outputScale);

    if (m_writeVelocity)
        m_data.m_hVelocity = builder.CreateColourOutput(m_velocityName.c_str(), 1, 1, m_velocityRenderTargetFormat, &outputScale);

    if (DebugWritePosBuffer)
        m_data.m_hPosition = builder.CreateColourOutput(m_positionName.c_str(), 1, 1, DeviceRenderTargetFormat_DefaultColourTarget, &outputScale);

    builder.SetAlias(m_renderGraphScene, GraphBuilder2::SceneOutput::DeferredDiffuse, m_data.m_hDiffuse);
    builder.SetAlias(m_renderGraphScene, GraphBuilder2::SceneOutput::DeferredSpecular, m_data.m_hSpecular);
    builder.SetAlias(m_renderGraphScene, GraphBuilder2::SceneOutput::DeferredNormals, m_data.m_hNormal);
    builder.SetAlias(m_renderGraphScene, GraphBuilder2::SceneOutput::DeferredVelocity, m_data.m_hVelocity);
    builder.SetAlias(m_renderGraphScene, GraphBuilder2::SceneOutput::Depth, m_data.m_hDepth);
    builder.SetAlias(m_renderGraphScene, GraphBuilder2::SceneOutput::Final, m_data.m_hOutput);

    char passName[256];

    // GatherPassSetups()
    // skybox (or clear) pass
    // note: writes directly to output (resolve) buffer because we don't want lighting
    {
        GraphBuilder2::PassSetup setup;
        setup.AddOutput(GraphBuilder2::OutputRef(m_data.m_hOutput, HasSkyBox() ? LoadOp::DontCare : LoadOp::Clear));
        setup.AddOutput(GraphBuilder2::OutputRef(m_data.m_hDepth, LoadOp::DontCare));
        if (m_writeVelocityInSkyBox)
        {
            GraphBuilder2::OutputRef velocityOutput(m_data.m_hVelocity, LoadOp::DontCare);
            velocityOutput.m_clearColour = &VelocityClearColour;
            setup.AddOutput(velocityOutput);
        }
        setup.m_callbackID = Callback_SkyBox;
        setup.m_depthStencil.m_stencilClear = true; // also force depth clear
        ///setup.ReduceSize(m_downscale); // fix: first reference of depth. for deferred pass, we'll need depth to be same size as other attachments [TODO: we don't work off "first reference" fixme]

        sprintf(passName, "%s-skybox", GetName());
        builder.AddPass(passName, setup);
    }

    // optional 'light binning'
    if (m_deferredLightingType == DeferredLightingType_Tiled)
        m_tiledLighting.AddEarlyPassSetup(builder, Callback_GenerateTiliedLighting);

    // render opaque objects to gbuffer << i'm just going to inline SetupGenericOutputPass()
    {
        GraphBuilder2::PassSetup setup;
        LoadOp loadOp = DebugClearGBuffer ? LoadOp::Clear : LoadOp::DontCare;

        setup.m_callbackID = Callback_Opaque;
        setup.AddOutput(GraphBuilder2::OutputRef(m_data.m_hDiffuse, loadOp));
        setup.AddOutput(GraphBuilder2::OutputRef(m_data.m_hSpecular, loadOp));
        setup.AddOutput(GraphBuilder2::OutputRef(m_data.m_hNormal, loadOp));
        if (DebugWritePosBuffer)
            setup.AddOutput(GraphBuilder2::OutputRef(m_data.m_hPosition, loadOp));
        if (m_writeVelocity)
        {
            GraphBuilder2::OutputRef velocityOutput(m_data.m_hVelocity, m_writeVelocityInSkyBox ? LoadOp::Load : loadOp);
            velocityOutput.m_clearColour = &VelocityClearColour;
            setup.AddOutput(velocityOutput);
        }
        setup.AddOutput(GraphBuilder2::OutputRef(m_data.m_hDepth, LoadOp::Load));
        ///setup.ReduceSize(m_downscale);

        sprintf(passName, "%s-opaque", GetName());
        builder.AddPass(passName, setup);
    }

    // main lighting passes
    if (m_deferredLightingType == DeferredLightingType_Tiled)
        m_tiledLighting.AddMainPassSetups(m_data, builder, builderParams);
    else
        m_stencilLighting.AddMainPassSetups(GetName(), m_data, builder, Callback_StencilResolve);

    // transparent pass
    {
        GraphBuilder2::PassSetup setup;

        setup.AddOutput(GraphBuilder2::OutputRef(m_data.m_hOutput, LoadOp::Load, BlendMode_Add)); // note: despite setting add here, we'll still need add on any shaders we use in this pass
        setup.AddOutput(GraphBuilder2::OutputRef(m_data.m_hDepth, LoadOp::Load));
        setup.m_callbackID = Callback_Transparent;
        setup.m_isResult = true;

        sprintf(passName, "%s-transparent", GetName());
        builder.AddPass(passName, setup);
    }

    return true;
#else
    return false;
#endif
}

#ifndef GRAPH_BUILDER_DISABLE_LEGACY
void DeferredSceneGraphNode::GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups)
{
    char passName[256];
    const char* depthName = (m_depthName == SceneGraphNode::DefaultDepthTarget) ? GraphBuilder::PassSetup::AttachmentNameDepth : m_depthName;

    DeferredPassSetupData data;
    data.m_applyPassPipelineStateVariant = &m_applyPassPipelineStateVariant;
    data.m_debugWritePosBuffer = DebugWritePosBuffer;
    data.m_diffuseName = m_diffuseName.c_str();
    data.m_specularName = m_specularName.c_str();
    data.m_normalName = m_normalName.c_str();
    data.m_depthName = depthName;
    data.m_shadowCallback = m_shadowCallback;
    data.m_outputName = m_outputName.c_str();

    // skybox (or clear) pass
    // note: writes directly to output (resolve) buffer because we don't want lighting
    {
        sprintf(passName, "%s-skybox", GetName());

        GraphBuilder::PassSetup setup(templateData, passName);
        setup.AddColourOutput(m_outputName.c_str(), BlendMode_None, HasSkyBox() ? LoadOp::DontCare : LoadOp::Clear);
        setup.AddDepthOutput(depthName);
        if (m_writeVelocityInSkyBox)
            setup.AddColourOutput(m_velocityName.c_str(), BlendMode_None, LoadOp::DontCare, m_velocityRenderTargetFormat, &VelocityClearColour);
        setup.SetRenderCallback(Callback_SkyBox);
        setup.SetStencilClear(true); // also force depth clear
        setup.ReduceSize(m_downscale); // fix: first reference of depth. for deferred pass, we'll need depth to be same size as other attachments
        passSetups.push_back(setup);
    }

    // optional 'light binning'
    if (m_deferredLightingType == DeferredLightingType_Tiled)
        m_tiledLighting.AddEarlyPassSetup(GetName(), templateData, passSetups, Callback_GenerateTiliedLighting);

    // render opaque objects to gbuffer
    {
        sprintf(passName, "%s-opaque", GetName());

        GraphBuilder::PassSetup setup(templateData, passName);
        SetupGenericOutputPass(setup, DebugClearGBuffer ? LoadOp::Clear : LoadOp::DontCare);
        setup.SetRenderCallback(Callback_Opaque);
        passSetups.push_back(setup);
    }

    // main lighting passes
    if (m_deferredLightingType == DeferredLightingType_Tiled)
        m_tiledLighting.AddMainPassSetups(GetName(), data, templateData, passSetups);
    else
        m_stencilLighting.AddMainPassSetups(GetName(), data, templateData, passSetups, Callback_StencilResolve);

    // transparent pass
    {
        sprintf(passName, "%s-transparent", GetName());

        GraphBuilder::PassSetup setup(templateData, passName);
        setup.AddColourOutput(m_outputName.c_str(), BlendMode_Add, LoadOp::Load); // note: despite setting add here, we'll still need add on any shaders we use in this pass
        setup.AddDepthOutput(depthName);
        setup.SetRenderCallback(Callback_Transparent);
        setup.SetIsResult();
        passSetups.push_back(setup);
    }
}
#endif

void DeferredSceneGraphNode::Attach(Device* device)
{
    if (m_deferredLightingType == DeferredLightingType_Stencil)
        m_stencilLighting.Attach(device);
}

void DeferredSceneGraphNode::Detach(Device* device)
{
    if (m_deferredLightingType == DeferredLightingType_Stencil)
        m_stencilLighting.Detach(device);
}

void DeferredSceneGraphNode::RenderSubPass(Device* device, const RenderData& renderData)
{
    size_t numLights;
    const Light* lights = m_viewLighting.GetDeferredLights(numLights);

    switch (renderData.m_callbackID)
    {
    case Callback_SkyBox:
        device->PushPipelineStateVariant(m_skyboxPipelineStateVariant);
        RenderScene(device, SceneRenderPass_SkyBox);
        device->PopPipelineStateVariant();
        break;

    case Callback_GenerateTiliedLighting:
        assertm(m_deferredLightingType == DeferredLightingType_Tiled, "PreOpaque pass only applicable to tiled lighting");
        m_tiledLighting.Render(device, renderData, lights, numLights);
        break;

    case Callback_Opaque:
        device->PushPipelineStateVariant(m_mainPassPipelineStateVariant);
        device->PushPipelineStateVariant(m_stencilWritePipelineStateVariant);
        RenderScene(device, SceneRenderPass_Opaque);
        device->PopPipelineStateVariant();
        device->PopPipelineStateVariant();
        break;

    case Callback_MainResolve:
        assertm(false, "no callback used. enum is just present to indicate flow");
        break;

    case Callback_StencilResolve:
        assertm(m_deferredLightingType == DeferredLightingType_Stencil, "PreOpaque pass only applicable to tiled lighting");
        m_stencilLighting.Render(device, renderData, lights, numLights);
        m_viewLighting.SetGlobalLightsOnDevice(device); // restore the lights corrupted during Callback_Lighting
        break;

    case Callback_Transparent:
        RenderScene(device, SceneRenderPass_Transparent);
        break;
    }
}
