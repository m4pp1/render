#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowCallback.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowCasterSceneGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#ifndef GRAPH_BUILDER_DISABLE_LEGACY
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#endif

void ShadowCallback::ApplyToSubPassSetupAndVariant(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams, GraphBuilder2::PassSetup& shadowReceiverSubPassSetup, PipelineStateVariant& variant)
{
    // explicitly adding a pass input will ensure the image has been transitioned properly by Graph
    // note: no custom sampler, the one from ShadowSceneRendererPass is used
#if 0
    const char* shadowMapName = m_node->m_depthName;
    assert(shadowMapName);

    GraphBuilder2::ResourceHandle hShadowTexture = builder.FindResourceByName(shadowMapName); // TODO: we should pass a handle instead of looking this up again
#else
    GraphBuilder2::ResourceHandle hShadowTexture = builderParams.GetSceneAlias(m_node->m_renderGraphScene, GraphBuilder2::SceneOutput::Depth);
#endif

    GraphBuilder2::InputRef inputRef("g_shadowTexture", hShadowTexture, ShaderType::ShaderType_Frag);
    inputRef.m_aspect = GraphBuilder2::Aspect::Depth; // TODO: possibly aspect should be an optional ctor param
    inputRef.m_skipDescriptorWrite = true;
    shadowReceiverSubPassSetup.AddInput(inputRef);

    variant.m_additionalDefines[ShaderType_Frag].push_back(ShaderDefine("USE_SHADOWS", "1"));
#ifdef CASCADING_SHADOW_MAPS
    variant.m_additionalDefines[ShaderType_Frag].push_back(ShaderDefine("CASCADING_SHADOW_MAPS", "1"));
#endif
}

#ifndef GRAPH_BUILDER_DISABLE_LEGACY
void ShadowCallback::ApplyToSubPassSetupAndVariant(GraphBuilder::PassSetup& shadowReceiverSubPassSetup, PipelineStateVariant& variant)
{
    // explicitly adding a pass input will ensure the image has been transitioned properly by Graph
    // note: no custom sampler, the one from ShadowSceneRendererPass is used
    const char* shadowMapName = m_node->m_depthName;
    assert(shadowMapName);
    shadowReceiverSubPassSetup.AddFragDepthPassInput("g_shadowTexture", shadowMapName, true);

    variant.m_additionalDefines[ShaderType_Frag].push_back(ShaderDefine("USE_SHADOWS", "1"));
#ifdef CASCADING_SHADOW_MAPS
    variant.m_additionalDefines[ShaderType_Frag].push_back(ShaderDefine("CASCADING_SHADOW_MAPS", "1"));
#endif
}
#endif

const ShadowFameData* ShadowCallback::GetFrameData()
{
    return &m_node->m_shadowFrameData;
}
