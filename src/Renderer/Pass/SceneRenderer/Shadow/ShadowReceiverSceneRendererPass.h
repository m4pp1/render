#pragma once
#include "Renderer/Pass/SceneRenderer/SceneRendererPass.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowCallback.h"
#include "RenderAPI/Device.h"

class ShadowReceiverSceneRendererPass : public SceneRendererPass
{
public:
    ShadowReceiverSceneRendererPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, ShadowCallback* shadowCallback, const int sceneRendererFlags, const int sceneFlags)
        : SceneRendererPass(sceneName, format, downscale, depthName, sceneRendererFlags, sceneFlags)
        , m_shadowCallback(shadowCallback)
    {
    }

    void Begin(Device* device) override
    {
        device->Shadow_SetCallback(m_shadowCallback);

        SceneRendererPass::Begin(device);
    }

    void End(Device* device) override
    {
        SceneRendererPass::End(device);

        device->Shadow_SetCallback(nullptr);
    }

private:
    ShadowCallback* m_shadowCallback;
};
