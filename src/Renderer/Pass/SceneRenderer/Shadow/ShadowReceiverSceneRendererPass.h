#pragma once
#include "Renderer/Pass/SceneRenderer/SceneRendererPass.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowCallback.h"

class ShadowReceiverSceneRendererPass : public SceneRendererPass
{
public:
    ShadowReceiverSceneRendererPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, ShadowCallback* shadowCallback, const int sceneRendererFlags, const int sceneFlags)
        : SceneRendererPass(sceneName, format, downscale, depthName, sceneRendererFlags, sceneFlags)
        , m_shadowCallback(shadowCallback)
    {
    }

    void Begin(Device* device)
    {
        if (m_shadowCallback)
            m_shadowCallback->BeginMainPass(device);

        SceneRendererPass::Begin(device);
    }

    void End(Device* device)
    {
        SceneRendererPass::End(device);

        if (m_shadowCallback)
            m_shadowCallback->EndMainPass(device);
    }

private:
    ShadowCallback* m_shadowCallback;
};
