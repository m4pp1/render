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
#include "RenderAPI/Device.h"

class ShadowSceneRendererRenderPass : public SceneRendererPass
{
public:
    ShadowSceneRendererRenderPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const bool hasSkyBox);
    
    // >> we only actually *need* this for forward rendering, though it might be nice to move the shadowmap texture into the lighting descriptor set
    void Attach_SetOutputTextures(Device* device, const std::vector<Texture*>& outputTextures, const std::vector<MaterialSetup::CustomSamplerSetup>& customSamplerSetups)
    {
        SceneRendererPass::Attach_SetOutputTextures(device, outputTextures, customSamplerSetups);

        Texture* depthTexture = outputTextures[1]; // depth texture (obviously once colour write is optional, we'll need to search for the depth texture / change this index)
        device->ShadowMap_Attach(depthTexture, customSamplerSetups[0].m_samplerSetup);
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

    static void PopulateSampler(TextureSamplerSetup& sampler)
    {
        sampler.m_uAddressing = sampler.m_vAddressing = TextureSamplerSetup::Addressing_Border;
        sampler.m_border = TextureSamplerSetup::Border_OpaqueWhite;
    }

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
    {
        SubPassSetup setup(templateData, GetName());

        TextureSamplerSetup sampler;
        PopulateSampler(sampler);
        setup.AddFragCustomSampler("dummy", sampler, true); // tbh we could just create this sampler in Attach_SetOutputTextures() instead

        setup.AddColourOutput(GetName(), BlendMode_None, m_hasSkyBox ? LoadOp_DontCare : LoadOp_Clear);
        setup.AddDepthOutput(m_depthName);
        setup.SetRenderCallback(0);
        setup.SetIsResult();
        setup.SetStencilClear(true); // also force depth clear
        setup.ReduceSize(m_downscale);
        subPassSetups.push_back(setup);
    }

    void TweakEventRaised(int id) override;

private:
    ShadowParams m_shadowParams;
};
