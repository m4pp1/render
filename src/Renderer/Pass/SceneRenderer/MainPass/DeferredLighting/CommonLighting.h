#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowCallback.h"

static constexpr size_t MaxDeferredLights = 256;

namespace GraphBuilder2 { enum class ResourceHandle; }

struct DeferredPassSetupData
{
    #ifdef GRAPH_BUILDER_DISABLE_LEGACY
    #else
    const char* m_diffuseName;
    const char* m_specularName;
    const char* m_normalName;
    const char* m_depthName;
    const char* m_outputName;
    #endif
    ShadowCallback* m_shadowCallback;

    GraphBuilder2::ResourceHandle m_hDiffuse;
    GraphBuilder2::ResourceHandle m_hSpecular;
    GraphBuilder2::ResourceHandle m_hNormal;
    GraphBuilder2::ResourceHandle m_hPosition;

    GraphBuilder2::ResourceHandle m_hVelocity;

    GraphBuilder2::ResourceHandle m_hDepth;
    GraphBuilder2::ResourceHandle m_hOutput;

    PipelineStateVariant* m_applyPassPipelineStateVariant = nullptr;
    bool m_debugWritePosBuffer = false;
};
