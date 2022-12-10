#pragma once
#include "Renderer/Pass/SceneRenderer/SceneRendererPass.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowPassConfig.h"

class ShadowReceiverSceneRendererPass : public SceneRendererPass
{
public:
    ShadowReceiverSceneRendererPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, ShadowPassConfig* shadowPassConfig, const int sceneRendererFlags, const int sceneFlags)
        : SceneRendererPass(sceneName, format, downscale, depthName, sceneRendererFlags, sceneFlags)
        , m_shadowPassConfig(shadowPassConfig)
    {
    }

    void Begin(Device* device)
    {
        if (m_shadowPassConfig)
            m_shadowPassConfig->BeginMainPass(device);

        SceneRendererPass::Begin(device);
    }

    void End(Device* device)
    {
        SceneRendererPass::End(device);

        if (m_shadowPassConfig)
            m_shadowPassConfig->EndMainPass(device);
    }

private:
    ShadowPassConfig* m_shadowPassConfig;
};
