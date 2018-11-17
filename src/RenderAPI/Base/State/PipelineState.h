#pragma once
#include "stdafx.h"
#include "RenderAPI/DeviceTypes.h"
#include "RenderAPI/Base/State/RasteriserState.h"
#include "RenderAPI/Base/State/DepthStencilState.h"
#include "RenderAPI/Base/State/BlendState.h"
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
    {
    }

    const LightingConfig*   m_overrideLightingConfig;
    RasteriserStateSetup    m_rasterization;
    DepthStencilStateSetup  m_depthStencil;
    BlendStateSetup         m_blend;

private:
    const std::shared_ptr<const ShaderCode>     m_vertexCode;
    const std::shared_ptr<const ShaderCode>     m_fragmentCode;
    const std::shared_ptr<const VertexLayout>   m_vertexLayout;
    const DeviceTopology    m_topology;
};


class PipelineState
{
public:
    virtual ~PipelineState() {}

protected:
    PipelineState() {}
    PipelineState(const PipelineState&);
};