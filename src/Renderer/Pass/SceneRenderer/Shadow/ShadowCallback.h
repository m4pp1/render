#pragma once
#include "RenderAPI/Core/Camera/Shadows.h"
#include "Renderer/Pass/Base/GraphNode.h"

struct PipelineStateVariant;
namespace GraphBuilder2 { struct PassSetup; }

// data for Receiver pass to use to refer back to the Caster pass
// - in practice this is a bit more than a callback, but not much more
// - ShadowCasterSceneGraphNode could derive IShadowCallback, 
//   but we still need to add functionality, so we'd add dependencies
// - m_attachData could also move to ShadowCasterSceneGraphNode,
//   but i'm not convinced there's any benefit
struct ShadowCallback : IShadowCallback
{
    // pass-creation-time data
    class ShadowCasterSceneGraphNode* m_node;

    // attach-time data (strictly: this is platform specific)
    ShadowAttachData m_attachData;

    // sub-pass gather time callback
    void ApplyToSubPassSetupAndVariant(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams, GraphBuilder2::PassSetup& shadowReceiverSubPassSetup, PipelineStateVariant& variant);
    #ifdef GRAPH_BUILDER_DISABLE_LEGACY
    #else
    void ApplyToSubPassSetupAndVariant(GraphBuilder::PassSetup& shadowReceiverSubPassSetup, PipelineStateVariant& variant);
    #endif

    // IShadowCallback implementation, called by RenderAPI
    const ShadowAttachData* GetAttachData() override { return &m_attachData; }
    const ShadowFameData* GetFrameData() override;
};
