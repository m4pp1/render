#pragma once
#include "RenderAPI/Core/Camera/Shadows.h"
#include "Renderer/Pass/Base/GraphNode.h"

// data for Receiver pass to use to refer back to the Caster pass
// - in practice this is a bit more than a callback, but not much more
// - ShadowCasterSceneRendererPass could derive IShadowCallback, 
//   but we still need to add functionality, so we'd add dependencies
// - m_attachData could also move to ShadowCasterSceneRendererPass,
//   but i'm not convinced there's any benefit
struct ShadowCallback : IShadowCallback
{
    // pass-creation-time data
    class ShadowCasterSceneRendererPass* m_pass;

    // attach-time data (strictly: this is platform specific)
    ShadowAttachData m_attachData;

    // sub-pass gather time callback
    void ApplyToSubPassSetup(GraphNode::SubPassSetup& shadowReceiverSubPassSetup, PipelineStateVariant& variant);

    // IShadowCallback implementation, called by RenderAPI
    const ShadowAttachData* GetAttachData() override { return &m_attachData; }
    const ShadowFameData* GetFrameData() override;
};
