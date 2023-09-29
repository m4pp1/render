// TODO: 
// - since we generally issue our calls from within a scene render, 
//   this really should be done as part of BaseScenePostProcess (or we duplicate per Scene).
//   the problem with that is our debug output would end up post-processed :S
// - these are reset per-view, this means any queueing before the view begins will be lost.
//   potentially we'd have some 'non view' lists for each, and a per-frame reset
#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/DeviceTimer.h"
#include "Maths/Smooth.h"

class DebugQueue;

class DebugGraphNode : public GraphNode, public DeviceInitable
{
public:
    DebugGraphNode();
    ~DebugGraphNode();

    // DeviceInitable interface
    void Init(Device* device) override;
    void Done(Device* device) override;
    void BeginView(Device* device) override;
    void SetCamera(Camera* camera) override;

    //
    void SetBorders(int borderTop, int borderBot);
    void FrameReset();
    DebugQueue* GetDebugQueue() { return m_debugQueue; }
    void SetStats(const FrameStats& frameStats, const glm::vec2& resolution);
    void SetPassTimings(const PassTimingVector& timings);

protected:
    bool Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) override;
    #ifndef GRAPH_BUILDER_DISABLE_LEGACY
    void GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups) override;
    #endif
    void Update(const TemplateData& templateData) override;
    bool MayNeedAdditionalTransitions() override { return true; }
    void GetAdditionalTransitions(PassHandle passHandle, const std::vector<Texture*>& inputTextures, const std::vector<Texture*>& outputTextures, std::vector<AdditionalTransition>& additionalTransitions) override;
    void Begin(Device* device) override;
    void PreRenderSubPass(Device* device, const std::vector<Texture*>& inputTextures, const std::vector<Texture*>& tempTextures, const int callbackID) override;
    void RenderSubPass(Device* device, const RenderData& renderData) override;
    void End(Device* device) override;

private:
    void NextTexture();
    void RenderDebugQueue();

    enum CallbackID
    {
        Callback_DepthTest,
        Callback_CopyZBuffer,
        Callback_Overlay, // including DebugQuad
        Callback_NoOp,
    };

    char m_statusText[256];
    float m_borderTop, m_borderBot;

    FrameStats m_frameStats;
    glm::vec2 m_resolution;
    Smooth<32> m_engineTime, m_acquireTime, m_presentTime, m_osTime, m_totalTime, m_fillTilesTime, m_gatherTime;

    float m_gpuTime;
    bool m_beginViewCalled;
    std::vector<PassTimingVector> m_timingHistory;
    PassTimingVector m_timings;

    Texture* m_texture;
    int m_textureLayer;
    glm::vec2 m_buttonMin, m_buttonMax;
    int m_lastButtons;

    DebugQueue* m_debugQueue;
    bool m_needsZBufferConvert;
    bool m_needsZBufferConvertInv;

    PassHandle m_copyZBufferSubPassIndex;
    PassHandle m_overlaySubPassIndexDefault, m_overlaySubPassIndexZBuffer;
};
