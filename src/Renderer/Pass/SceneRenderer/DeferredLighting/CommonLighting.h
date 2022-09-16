#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/State/PipelineState.h"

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
    const char* m_shadowName;
    const char* m_outputName;

    const PipelineStateVariant& m_applyPassPipelineStateVariant;
    bool m_debugWritePosBuffer;
};
