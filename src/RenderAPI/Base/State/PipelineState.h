#pragma once
#include "stdafx.h"
#include "RenderAPI/DeviceTypes.h"
#include "RenderAPI/Base/State/RasteriserState.h"
#include "RenderAPI/Base/State/DepthStencilState.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/DeviceTypes.h"

class LightingConfig;
class ShaderCode;
class VertexLayout;

class PipelineStateSetup
{
public:
    friend class DX11PipelineState;
    friend class VulkanPipelineState;

    PipelineStateSetup(
        std::shared_ptr<const ShaderCode> vertexCode,
        std::shared_ptr<const ShaderCode> fragmentCode,
        std::shared_ptr<const VertexLayout> vertexLayout,
        const DeviceTopology topology)
        : m_vertexCode(vertexCode)
        , m_fragmentCode(fragmentCode)
        , m_vertexLayout(vertexLayout)
        , m_topology(topology)
        , m_numOutputs(1)
    {
    }

    const LightingConfig*   m_overrideLightingConfig;
    RasteriserStateSetup    m_rasterization;
    DepthStencilStateSetup  m_depthStencil;
    BlendStateSetup         m_blend;
    uint32_t                m_numOutputs; // TODO: probably we could remove this if m_blend was a vector. would also mean we could control blend individually in Pass

private:
    const std::shared_ptr<const ShaderCode>     m_vertexCode;
    const std::shared_ptr<const ShaderCode>     m_fragmentCode;
    const std::shared_ptr<const VertexLayout>   m_vertexLayout;
    const DeviceTopology    m_topology;
};

// a PipelineState will be bound with a PipelineStateVariant, to allow some runtime flexibility
struct PipelineStateVariant
{
    PipelineStateVariant() : m_numOutputs(1) { RebuildHash(); }

    uint32_t                m_numOutputs;
    ShaderDefineVector      m_additionalFragDefines;
    // add things like wireframe (or maybe full 'RasteriserStateSetup* override'), possibly pass specifics

    typedef uint32_t        HashType;
    HashType                m_hash;
    void RebuildHash();
    static HashType DefaultHash() { PipelineStateVariant defaultVariant; defaultVariant.RebuildHash(); return defaultVariant.m_hash; }
};

class PipelineState
{
public:
    virtual ~PipelineState() {}

protected:
    PipelineState() {}
    PipelineState(const PipelineState&);
};