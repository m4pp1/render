#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowCallback.h"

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
    ShadowCallback* m_shadowCallback;
    const char* m_outputName;

    const PipelineStateVariant& m_applyPassPipelineStateVariant;
    bool m_debugWritePosBuffer;
};
