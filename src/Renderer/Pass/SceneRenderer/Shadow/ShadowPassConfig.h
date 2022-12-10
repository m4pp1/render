#pragma once
#include "RenderAPI/Core/Camera/ShadowParams.h"
#include "Renderer/Pass/Pass.h"

struct ShadowPassConfig : ShadowCallback
{
    // persistant data
    const char* m_shadowMapName; // TODO: we could just get this from m_pass
    class ShadowCasterSceneRendererRenderPass* m_pass;

    // attach data (strictly: this is platform specific)
    ShadowAttachData m_attachData;

    // TODO: rename ApplyToSubPassSetup()
    void Apply(Pass::SubPassSetup& shadowReceiverSubPassSetup, PipelineStateVariant& variant);

    //
    const ShadowAttachData* GetAttachData() { return &m_attachData; }
    const ShadowData::CascadeData* GetCascadeData(int lightIndex) override;
    const ShadowParams::HLSL* GetGlobals() override;

    //
    void BeginMainPass(Device* device);
    void EndMainPass(Device* device);
};
