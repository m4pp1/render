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
#include "RenderAPI/Core/Camera/ShadowParams.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Device.h"

class DebugPass;
class DebugQueue;

// ideally this wouldn't be defined in this header, but this is some way of getting a block of data to the main pass and probably have some callbacks
// possibly this could even mostly just be a backpointer to ShadowSceneRendererRenderPass
struct ShadowPassConfig
{
    const char* m_shadowMapName;

    void Apply(Pass::SubPassSetup& shadowReceiverSubPassSetup, PipelineStateVariant& variant);
};

class ShadowSceneRendererRenderPass : public SceneRendererPass
{
public:
    static constexpr bool WriteColourBuffer = true; // enable for debugging

    ShadowSceneRendererRenderPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const int sceneRendererFlags);

    void SetDebugPass(DebugPass* debugPass, DebugQueue* debugQueue) { m_debugPass = debugPass; m_debugQueue = debugQueue; }
    void InitShadowParams(const bool forceCameraAt, const bool dynamicFrustum);
    //void SetHitPos(const glm::vec3& hitPos) { m_hitPos = hitPos; }
    void OverrideZFar(const float zFar);

    void SetupForCascades(Camera* sceneCamera, const Light& light, const glm::vec3* hitPos);
    
    ShadowPassConfig& GetShadowPassConfig() { return m_shadowPassConfig; }

    // >> we only actually *need* this for forward rendering, though it might be nice to move the shadowmap texture into the lighting descriptor set
    void Attach_SetOutputTextures(Device* device, const std::vector<Texture*>& outputTextures, const std::vector<MaterialSetup::CustomSamplerSetup>& customSamplerSetups)
    {
        SceneRendererPass::Attach_SetOutputTextures(device, outputTextures, customSamplerSetups);

        TextureSamplerSetup sampler;
        sampler.m_uAddressing = sampler.m_vAddressing = TextureSamplerSetup::Addressing_Border;
        //sampler.m_border = TextureSamplerSetup::Border_OpaqueWhite;

        Texture* depthTexture = outputTextures[WriteColourBuffer ? 1 : 0];
        device->ShadowMap_Attach(depthTexture, sampler);
    }

    void Detach(Device* device) override
    {
        device->ShadowMap_Detach();
    }
    // <<

    void Begin(Device* device) override;
    void Render(Device* device, const RenderData& renderData) override;
    void End(Device* device) override;

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups);
    void TweakEventRaised(int id) override;

private:
    void ReConfigure(const int layer);

private:
    ShadowPassConfig m_shadowPassConfig;

    PipelineStateVariant m_pipelineStateVariant;
    ShadowParams m_shadowParams;
    ShadowData m_shadowData;

    Camera* m_sceneCamera;
    Camera m_shadowCamera;
    bool m_capureCamera;
    Light m_light;
    DebugPass* m_debugPass;
    DebugQueue* m_debugQueue;
    Camera m_lightCamera, m_debugPassCamera; // TODO: we should handle this in DebugPass instead
    glm::vec3 m_hitPos;
};
