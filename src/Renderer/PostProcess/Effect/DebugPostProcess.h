// TODO: 
// - since we generally issue our calls from within a scene render, 
//   this really should be done as part of BaseScenePostProcess (or we duplicate per Scene).
//   the problem with that is our debug output would end up post-processed :S
// - these are reset per-view, this means any queueing before the view begins will be lost.
//   potentially we'd have some 'non view' lists for each, and a per-frame reset
#pragma once
#include "stdafx.h"
#include "Renderer/PostProcess/Base/PostProcess.h"
#include "Renderer/Camera/CameraInput.h"
#include "RenderAPI/Device.h"

class DebugPostProcess : public PostProcess, public DeviceInitable
{
public:
    DebugPostProcess()
        : PostProcess("debug")
    {
    }

    // DeviceInitable interface
    void Init(Device* device);
    void Done(Device* device);
    void BeginView(Device* device);
    void SetCamera(Camera* camera);

protected:
    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
    {
        PassSetup passSetup(templateData, "debug");
        passSetup.AddColourOutput(PassSetup::AttachmentNameSource);
        passSetup.AddDepthOutput(PassSetup::AttachmentNameDepth);
        passSetup.SetOutputLoadOp(LoadOp::LoadOp_Load);
        passSetup.SetRenderCallback(0);
        passSetup.SetIsResult();
        passSetups.push_back(passSetup);
    }

    void Render(Device* device, Material* material, const int callbackID);
};
