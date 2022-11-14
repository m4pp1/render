// Deferred rendering is preferable to Forward rendering when we a have a significant number of lights.
// the rationale is much of the lighting from forward rendering pixel shader cost is redundant as objects occlude one another,
// so instead we render all the geometry to Multiple Render Targets (aka a GBuffer): diffuse, specular and normal.
// then run fragment shaders over those buffers to light each pixel in the final image (ie. each final pixel on the screen is only ever lit once).
// note: transparency must be handled separately and uses classic forward rendering.

#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/DeferredSceneRendererPass.h"
#include "Renderer/Pass/SceneRenderer/DeferredLighting/CommonLighting.h"
#include "RenderAPI/Device.h"
#include "Renderer/View/ViewLighting.h"
#include "Renderer/Scene/SceneFlags.h"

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
const bool DebugWritePosBuffer = false;

// TODO: default clear colour is silly :P
const glm::vec4 VelocityClearColour(0, 0, 0, 0);

DeferredSceneRendererRenderPass::DeferredSceneRendererRenderPass(
    const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const char* shadowName,
    const int sceneRendererFlags,
    const DeferredLightingType deferredLightingType,
    const VelocityFormat velocityFormat)
    : SceneRendererPass(sceneName, format, downscale, depthName, sceneRendererFlags, SceneFlags_IsDeferredPass)
    , m_shadowName(shadowName)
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

    #ifdef CASCADING_SHADOW_MAPS
    if (shadowName)
        AddShaderDefineToVector(genericDefines, "CASCADING_SHADOW_MAPS", "1");
    #endif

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

DeferredSceneRendererRenderPass::~DeferredSceneRendererRenderPass()
{
}

void DeferredSceneRendererRenderPass::SetupGenericOutputPass(SubPassSetup& passSetup, const LoadOp loadOp) const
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
        Pass::LoadOp velocityLoadOp = m_writeVelocityInSkyBox ? LoadOp_Load : loadOp;
        passSetup.AddColourOutput(m_velocityName.c_str(), BlendMode_None, velocityLoadOp, m_velocityRenderTargetFormat, &VelocityClearColour);
    }
    passSetup.AddDepthOutput(m_depthName);
    passSetup.ReduceSize(m_downscale);
}

void DeferredSceneRendererRenderPass::GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
{
    char passName[256];

    DeferredPassSetupData data(m_applyPassPipelineStateVariant);
    data.m_diffuseName = m_diffuseName.c_str();
    data.m_specularName = m_specularName.c_str();
    data.m_normalName = m_normalName.c_str();
    data.m_depthName = m_depthName;
    data.m_shadowName = m_shadowName;
    data.m_outputName = m_outputName.c_str();
    data.m_debugWritePosBuffer = DebugWritePosBuffer;

    // skybox (or clear) pass
    // note: writes directly to output (resolve) buffer because we don't want lighting
    {
        sprintf(passName, "%s-skybox", GetName());

        SubPassSetup setup(templateData, passName);
        setup.AddColourOutput(m_outputName.c_str(), BlendMode_None, HasSkyBox() ? LoadOp_DontCare : LoadOp_Clear);
        setup.AddDepthOutput(m_depthName);
        if (m_writeVelocityInSkyBox)
            setup.AddColourOutput(m_velocityName.c_str(), BlendMode_None, LoadOp_DontCare, m_velocityRenderTargetFormat, &VelocityClearColour);
        setup.SetRenderCallback(Callback_SkyBox);
        setup.SetStencilClear(true); // also force depth clear
        setup.ReduceSize(m_downscale); // fix: first reference of depth. for deferred pass, we'll need depth to be same size as other attachments
        subPassSetups.push_back(setup);
    }

    // optional 'light binning'
    if (m_deferredLightingType == DeferredLightingType_Tiled)
        m_tiledLighting.AddEarlyPassSetup(GetName(), templateData, subPassSetups, Callback_GenerateTiliedLighting);

    // render opaque objects to gbuffer
    {
        sprintf(passName, "%s-opaque", GetName());

        SubPassSetup setup(templateData, passName);
        SetupGenericOutputPass(setup, DebugClearGBuffer ? Pass::LoadOp_Clear : Pass::LoadOp_DontCare);
        setup.SetRenderCallback(Callback_Opaque);
        subPassSetups.push_back(setup);
    }

    // main lighting passes
    if (m_deferredLightingType == DeferredLightingType_Tiled)
        m_tiledLighting.AddMainPassSetups(GetName(), data, templateData, subPassSetups);
    else
        m_stencilLighting.AddMainPassSetups(GetName(), data, templateData, subPassSetups, Callback_StencilResolve);

    // transparent pass
    {
        sprintf(passName, "%s-transparent", GetName());

        SubPassSetup setup(templateData, passName);
        setup.AddColourOutput(m_outputName.c_str(), BlendMode_Add, LoadOp_Load); // note: despite setting add here, we'll still need add on any shaders we use in this pass
        setup.AddDepthOutput(m_depthName);
        setup.SetRenderCallback(Callback_Transparent);
        setup.SetIsResult();
        subPassSetups.push_back(setup);
    }
}

void DeferredSceneRendererRenderPass::Attach(Device* device)
{
    if (m_deferredLightingType == DeferredLightingType_Stencil)
        m_stencilLighting.Attach(device);
}

void DeferredSceneRendererRenderPass::Detach(Device* device)
{
    if (m_deferredLightingType == DeferredLightingType_Stencil)
        m_stencilLighting.Detach(device);
}

void DeferredSceneRendererRenderPass::Render(Device* device, const RenderData& renderData)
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
        m_viewLighting.SetGlobalLightsOnDevice(device, true); // restore the lights corrupted during Callback_Lighting
        break;

    case Callback_Transparent:
        RenderScene(device, SceneRenderPass_Transparent);
        break;
    }
}
