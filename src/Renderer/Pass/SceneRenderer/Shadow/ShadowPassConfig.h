#pragma once
#include "RenderAPI/Core/Camera/ShadowParams.h"
#include "Renderer/Pass/Pass.h"

// data for Receiver pass to use to refer back to the Caster pass
struct ShadowPassConfig : ShadowCallback
{
    // pass-creation-time data
    class ShadowCasterSceneRendererPass* m_pass;

    // attach-time data (strictly: this is platform specific)
    ShadowAttachData m_attachData;

    // sub-pass gather time callback
    void ApplyToSubPassSetup(Pass::SubPassSetup& shadowReceiverSubPassSetup, PipelineStateVariant& variant);

    // ShadowCallback implementation, called by RenderAPI
    const ShadowAttachData* GetAttachData() override { return &m_attachData; }
    const ShadowFameData::CascadeData* GetCascadeData(int lightIndex) override;
    const ShadowParams::HLSL* GetGlobals() override;

    // helpers used during Pass rendering
    void BeginMainPass(Device* device);
    void EndMainPass(Device* device);
};
