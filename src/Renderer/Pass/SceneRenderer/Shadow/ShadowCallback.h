#pragma once
#include "RenderAPI/Core/Camera/Shadows.h"
#include "Renderer/Pass/Pass.h"

// data for Receiver pass to use to refer back to the Caster pass
// TODO: in practice this is a bit more than a callback, we could move m_attachData into Caster and just make this a springboard)
struct ShadowCallback : IShadowCallback
{
    // pass-creation-time data
    class ShadowCasterSceneRendererPass* m_pass;

    // attach-time data (strictly: this is platform specific)
    ShadowAttachData m_attachData;

    // sub-pass gather time callback
    void ApplyToSubPassSetup(Pass::SubPassSetup& shadowReceiverSubPassSetup, PipelineStateVariant& variant);

    // IShadowCallback implementation, called by RenderAPI
    const ShadowAttachData* GetAttachData() override { return &m_attachData; }
    const ShadowFameData* GetFrameData() override;

    // helpers used during Pass rendering
    void BeginMainPass(Device* device);
    void EndMainPass(Device* device);
};
