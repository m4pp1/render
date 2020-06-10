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

class DebugPass : public Pass, public DeviceInitable
{
public:
    DebugPass()
        : Pass("debug")
    {
    }

    // DeviceInitable interface
    void Init(Device* device);
    void Done(Device* device);
    void BeginView(Device* device);
    void SetCamera(Camera* camera);

    //
    void SetStats(float updateTime, float lastPresentTime);
    void SetPassTimings(const PassTimingVector& timings);

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
    {
        SubPassSetup setup(templateData, "debug");
        setup.AddColourOutput(SubPassSetup::AttachmentNameSource, BlendMode_None, LoadOp_Load);
#ifdef ANDROID
        // TEMP: remove Depth, as nothing else has written to it and we are reading
#else
        setup.AddDepthOutput(SubPassSetup::AttachmentNameDepth);
#endif
        setup.SetRenderCallback(0);
        setup.SetIsResult();
        subPassSetups.push_back(setup);
    }

    void Render(Device* device, const RenderData& renderData);

private:
    char m_statusText[256];

    float m_updateTime, m_renderTime, m_lastPresentTime;
    std::vector<PassTimingVector> m_timingHistory;
    PassTimingVector m_timings;
};
