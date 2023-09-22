// custom SceneGraphNode for shadow rendering
// ultimately we could roll this is into [Forward|Deferred]SceneGraphNode
// currently it feels right that it's separate, largely because it uses its own camera
//
// "shadow mapping"
// - https://learnopengl.com/Advanced-Lighting/Shadows/Shadow-Mapping
// - http://www.rastertek.com/dx11tut40.html (sets up a *perspective* matrix for the light?!)

#pragma once
#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowCallback.h"
#include "Renderer/Pass/SceneRenderer/SceneGraphNode.h"
#include "Renderer/Scene/SceneRenderPass.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Core/Camera/Shadows.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Device.h"

class DebugQueue;

class ShadowCasterSceneGraphNode : public SceneGraphNode
{
public:
    friend struct ShadowCallback;

    static constexpr bool WriteColourBuffer = true; // enable for debugging

    ShadowCasterSceneGraphNode(const char* sceneName, GraphBuilder2::Scene scene, DeviceRenderTargetFormat format, int downscale, const char* depthName, const int sceneRendererFlags);

    ShadowConstants& GetShadowConstants() { return m_shadowConstants; }
    void SetDebugQueue(DebugQueue* debugQueue) { m_debugQueue = debugQueue; }
    void InitShadowParams(const bool forceCameraAt, const bool dynamicFrustum);
    const float GetAspectRatio() const { return m_aspectRatio; }
    void OverrideZFar(const float zFar);

    void SetupForCascades(Camera* sceneCamera, const Light& light, const glm::vec3* hitPos);
    
    ShadowCallback& GetShadowCallback() { return m_shadowCallback; }

    void Attach_SetOutputTextures(Device* device, const std::vector<Texture*>& outputTextures, const std::vector<MaterialSetup::CustomSamplerSetup>& customSamplerSetups) override;
    void Detach(Device* device) override;

    void Begin(Device* device) override;
    void RenderSubPass(Device* device, const RenderData& renderData) override;
    void End(Device* device) override;

protected:
    bool Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) override;
    #ifndef GRAPH_BUILDER_DISABLE_LEGACY
    void GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups) override;
    #endif
    void TweakEventRaised(int id) override;

private:
    void ReConfigure(const int layer);

private:
    ShadowCallback m_shadowCallback;

    PipelineStateVariant m_pipelineStateVariant;
    ShadowConstants m_shadowConstants;
    ShadowFameData m_shadowFrameData;

    Camera* m_sceneCamera;
    Camera m_shadowCamera;
    bool m_captureCamera;
    Light m_light;
    DebugQueue* m_debugQueue;
    Camera m_lightCamera, m_debugPassCamera; // TODO: we should handle this in DebugPass instead
    glm::vec3 m_hitPos;
    float m_queuedOrthoZFar;
    float m_aspectRatio;
};
