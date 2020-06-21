// TODO: 
// - since we generally issue our calls from within a scene render, 
//   this really should be done as part of BaseScenePostProcess (or we duplicate per Scene).
//   the problem with that is our debug output would end up post-processed :S
// - these are reset per-view, this means any queueing before the view begins will be lost.
//   potentially we'd have some 'non view' lists for each, and a per-frame reset
#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Pass.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/DeviceTimer.h"
#include "Maths/Smooth.h"

class DebugPass : public Pass, public DeviceInitable
{
public:
    DebugPass()
        : Pass("debug")
        , m_beginViewCalled(false)
    {
    }

    // DeviceInitable interface
    void Init(Device* device);
    void Done(Device* device);
    void BeginView(Device* device);
    void SetCamera(Camera* camera);

    //
    void SetStats(const FrameStats& frameStats, const glm::vec2& resolution);
    void SetPassTimings(const PassTimingVector& timings);

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
    {
        SubPassSetup setup(templateData, "debug");
        setup.AddColourOutput(SubPassSetup::AttachmentNameSource, BlendMode_None, LoadOp_Load);
        setup.AddDepthOutput(SubPassSetup::AttachmentNameDepth);
        setup.SetRenderCallback(0);
        setup.SetIsResult();
        subPassSetups.push_back(setup);
    }

    void Render(Device* device, const RenderData& renderData);

private:
    char m_statusText[256];

    FrameStats m_frameStats;
    glm::vec2 m_resolution;
    Smooth<32> m_engineTime, m_acquireTime, m_presentTime, m_osTime, m_totalTime, m_fillTilesTime, m_gatherTime;

    float m_gpuTime;
    bool m_beginViewCalled;
    std::vector<PassTimingVector> m_timingHistory;
    PassTimingVector m_timings;

    Texture* m_texture;
};
