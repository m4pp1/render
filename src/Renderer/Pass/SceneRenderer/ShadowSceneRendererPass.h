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
    ShadowSceneRendererRenderPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const bool hasSkyBox)
        : SceneRendererPass(sceneName, format, downscale, depthName, hasSkyBox, 0)
    {
    }

    void Render(Device* device, const RenderData& renderData)
    {
        ScopedDebugEvent scope(device, GetSceneRenderPassName((SceneRenderPass)SceneRenderPass_Shadow));

        RenderScene(device, SceneRenderPass_Shadow);
    }

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
    {
        SubPassSetup setup(templateData, GetName());
        setup.AddColourOutput(GetName(), BlendMode_None, m_hasSkyBox ? LoadOp_DontCare : LoadOp_Clear);
        setup.AddDepthOutput(m_depthName);
        setup.SetRenderCallback(0);
        setup.SetIsResult();
        setup.SetStencilClear(true); // also force depth clear
        setup.ReduceSize(m_downscale);
        subPassSetups.push_back(setup);
    }
};
