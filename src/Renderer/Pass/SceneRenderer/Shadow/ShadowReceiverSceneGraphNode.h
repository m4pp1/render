#pragma once
#include "Renderer/Pass/SceneRenderer/SceneGraphNode.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowCallback.h"
#include "RenderAPI/Device.h"

class ShadowReceiverSceneGraphNode : public SceneGraphNode
{
public:
    ShadowReceiverSceneGraphNode(
        const char* sceneName, GraphBuilder2::Scene scene,
        DeviceRenderTargetFormat format, int downscale, const char* depthName, 
        ShadowCallback* shadowCallback, const int sceneRendererFlags, const int sceneFlags, const int scenePassCullMask) // TODO: move callback param order?
        : SceneGraphNode(sceneName, scene, format, downscale, depthName, sceneRendererFlags, sceneFlags, scenePassCullMask)
        , m_shadowCallback(shadowCallback)
    {
    }

    void Begin(Device* device) override
    {
        device->Shadow_SetCallback(m_shadowCallback);

        SceneGraphNode::Begin(device);
    }

    void End(Device* device) override
    {
        SceneGraphNode::End(device);

        device->Shadow_SetCallback(nullptr);
    }

private:
    ShadowCallback* m_shadowCallback;
};
