#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowCasterSceneRendererPass.h" // for ShadowPassConfig (ideally it wouldn't be defined there)

struct ShadowPassConfig;

static constexpr size_t MaxDeferredLights = 256;

struct DeferredPassSetupData
{
    DeferredPassSetupData(PipelineStateVariant& applyPassVariant)
        : m_applyPassPipelineStateVariant(applyPassVariant)
        , m_debugWritePosBuffer(false)
    {
    }

    const char* m_diffuseName;
    const char* m_specularName;
    const char* m_normalName;
    const char* m_depthName;
    ShadowPassConfig* m_shadowPassConfig;
    const char* m_outputName;

    const PipelineStateVariant& m_applyPassPipelineStateVariant;
    bool m_debugWritePosBuffer;
};
