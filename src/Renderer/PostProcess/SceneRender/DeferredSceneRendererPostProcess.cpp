#include "stdafx.h"
#include "Renderer/PostProcess/SceneRender/DeferredSceneRendererPostProcess.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/DeviceOptions.h"

DeferredSceneRenderPostProcess::DeferredSceneRenderPostProcess(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName)
    : SceneRenderPostProcess(sceneName, format, downscale, depthName)
{
    char bufferName[256];

    sprintf_s(bufferName, "%s-diffuse", sceneName);
    m_diffuseName = bufferName;

    sprintf_s(bufferName, "%s-normal", sceneName);
    m_normalName = bufferName;

    sprintf_s(bufferName, "%s-specular", sceneName);
    m_specularName = bufferName;

    sprintf_s(bufferName, "%s-pos", sceneName);
    m_positionName = bufferName;

    m_lightVertUB.Init(&m_lightVertCB, sizeof(m_lightVertCB));

    ShaderDefineVector genericDefines;
    AddShaderDefineToVector(genericDefines, "DEFERRED_LIGHTING", "1");
    AddShaderDefineToVector(genericDefines, "DEFERRED_LIGHTING_DEBUG_POS_BUFFER", "1"); // ideally would have only defined this if LIGHTING also defined, but too fidly, so code will need to ifdef both
    #ifdef DEFERRED_LIGHTING_FLOAT_NORMALS
    AddShaderDefineToVector(genericDefines, "DEFERRED_LIGHTING_FLOAT_NORMALS", "1");
    #endif

    m_mainPassPipelineStateVariant.m_additionalFragDefines = genericDefines;
    m_mainPassPipelineStateVariant.m_numOutputs = 4;
    m_mainPassPipelineStateVariant.RebuildHash();

    m_applyPassPipelineStateVariant.m_additionalFragDefines = genericDefines;
    m_applyPassPipelineStateVariant.m_numOutputs = 2;
    m_applyPassPipelineStateVariant.RebuildHash();
}

void DeferredSceneRenderPostProcess::Update(const DeferredSceneRenderPostProcess::TemplateData& templateData)
{
    if (m_camera) // guard: startup calls us before Configure() has been called
    {
        m_lightVertCB.m_matInvProjection = DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, m_camera->GetProjMatrix()));
        m_lightVertUB.m_dirty = true;
    }
}

void DeferredSceneRenderPostProcess::GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
{
    char passName[256];

    {
        sprintf_s(passName, "%s-main", GetName());

        PassSetup passSetup(templateData, passName);
        passSetup.AddColourOutput(m_diffuseName.c_str());
        passSetup.AddColourOutput(m_specularName.c_str());
        passSetup.AddColourOutput(m_normalName.c_str());
        passSetup.AddColourOutput(m_positionName.c_str());
        passSetup.AddDepthOutput(m_depthName);
        passSetup.SetRenderCallback(0);
        passSetup.SetPipelineStateVariant(m_mainPassPipelineStateVariant);
        passSetup.SetIsMainPass(); // indicates we need LoadOp_Load and no shader/ubos created, not to be confused with PassChain::m_isMainPass which is legacy
        passSetup.SetDoesNotWriteAllPixels(); // unless we have a working skybox, can't guarantee we write all pixels
        passSetup.ReduceSize(m_downscale);
        passSetups.push_back(passSetup);
    }

    {
        sprintf_s(passName, "%s-applyLightGlobal", GetName());

        char outName[256];

        PassSetup passSetup(templateData, passName);
        passSetup.AddColourInput(m_diffuseName.c_str());
        passSetup.AddColourInput(m_specularName.c_str());
        passSetup.AddColourInput(m_normalName.c_str());
        //passSetup.AddColourInput(m_positionName.c_str()); // ultimately: uses m_depthName instead and does position reconstruction
        passSetup.AddDepthInput(m_depthName);

        sprintf_s(outName, "%s-lit", GetName());
        passSetup.AddColourOutput(outName);

        sprintf_s(outName, "%s-posout", GetName()); // DEFERRED_LIGHTING_DEBUG_POS_BUFFER (nb. which is set globally currently)
        passSetup.AddColourOutput(outName);

        passSetup.SetVertShader("DeferredLightingVertex.hlsl", &m_lightVertUB);
        passSetup.SetFragShader("DeferredLightingPixel.hlsl", nullptr, "LIGHTING,DIFFUSE_LIGHTING,SPECULAR_LIGHTING,AMBIENT_LIGHTING"); // cbLighting is set by default?
        // since we write all pixels, hopefully that'll mean we LoadOp_DontCare (check)
        passSetup.SetPipelineStateVariant(m_applyPassPipelineStateVariant);
        passSetup.SetIsResult();
        passSetups.push_back(passSetup);
    }

    // TODO: apply deferred light pass (likely we'll move the above to a helper and reuse lots). nb. needs to be additive, for example
}
