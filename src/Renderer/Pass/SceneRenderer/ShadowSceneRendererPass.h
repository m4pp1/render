// custom SceneRendererPass for shadow rendering
// ultimately we could roll this is into [Forward|Deferred]SceneRendererPass
// currently it feels right that it's separate, largely because it uses its own camera
//
// "shadow mapping"
// - https://learnopengl.com/Advanced-Lighting/Shadows/Shadow-Mapping
// - http://www.rastertek.com/dx11tut40.html (sets up a *perspective* matrix for the light?!)

#pragma once
#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/SceneRendererPass.h"
#include "Renderer/Scene/SceneRenderPass.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Device.h"

class ShadowSceneRendererRenderPass : public SceneRendererPass
{
public:
    static constexpr bool WriteColourBuffer = true; // enable for debugging

    ShadowSceneRendererRenderPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const int sceneRendererFlags);

    void InitShadowParams(const bool forceCameraAt, const bool dynamicFrustum, const bool castForFarPlane);
    bool CastForZFar();
    void OverrideZFar(const float zFar);

    // >> we only actually *need* this for forward rendering, though it might be nice to move the shadowmap texture into the lighting descriptor set
    void Attach_SetOutputTextures(Device* device, const std::vector<Texture*>& outputTextures, const std::vector<MaterialSetup::CustomSamplerSetup>& customSamplerSetups)
    {
        SceneRendererPass::Attach_SetOutputTextures(device, outputTextures, customSamplerSetups);

        TextureSamplerSetup sampler;
        sampler.m_uAddressing = sampler.m_vAddressing = TextureSamplerSetup::Addressing_Border;
        sampler.m_border = TextureSamplerSetup::Border_OpaqueWhite;

        Texture* depthTexture = outputTextures[WriteColourBuffer ? 1 : 0];
        device->ShadowMap_Attach(depthTexture, sampler);
    }

    void Detach(Device* device) override
    {
        device->ShadowMap_Detach();
    }
    // <<

    void Render(Device* device, const RenderData& renderData)
    {
        ScopedDebugEvent scope(device, GetSceneRenderPassName((SceneRenderPass)SceneRenderPass_Shadow));

        RenderScene(device, SceneRenderPass_Shadow);
    }

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
    {
        if (!WriteColourBuffer)
            m_pipelineStateVariant.m_additionalDefines[ShaderType_Frag].push_back(ShaderDefine("NO_COLOUR_WRITES", "1"));

        SubPassSetup setup(templateData, GetName());
        if (WriteColourBuffer)
            setup.AddColourOutput(GetName(), BlendMode_None, LoadOp_Clear);
        setup.AddDepthOutput(m_depthName);
        setup.SetRenderCallback(0);
        setup.SetIsResult();
        setup.SetStencilClear(true); // also force depth clear
        setup.ReduceSize(m_downscale);
        setup.SetPipelineStateVariant(m_pipelineStateVariant);
        subPassSetups.push_back(setup);
    }

    void TweakEventRaised(int id) override;

private:
    void UpdateShadowParams();

private:
    PipelineStateVariant m_pipelineStateVariant;
    ShadowParams m_shadowParams;
    bool m_inited;
};
