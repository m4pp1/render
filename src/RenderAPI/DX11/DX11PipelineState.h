// holds ALL state previously managed in separate state components
// (which are now legacy, other than their use here)
// deliberately not in the State/ subdir, as hopefully that can go when this is completed
#pragma once
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/DX11/State/DX11BlendState.h"
#include "RenderAPI/DX11/State/DX11DepthStencilState.h"
#include "RenderAPI/DX11/State/DX11RasteriserState.h"
#include "RenderAPI/DX11/DX11VertexShader.h"
#include "RenderAPI/DX11/DX11PixelShader.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"

class DX11PipelineState : public PipelineState
{
public:
    // TODO: overrideLightingConfig
    DX11PipelineState(
        Device* device,
        const ResourceName& resourceName,
        const PipelineStateSetup& setup)
        : m_topology(setup.m_topology)
        , m_defaultVariantHash(PipelineStateVariant::DefaultHash())
        , m_defaultVertexCode(setup.m_vertexCode)
        , m_defaultFragmentCode(setup.m_fragmentCode)
    {
        VariantData defaultVariant;
        defaultVariant.m_vertexShader = DX11VertexShader::Create(device->m_device, (ShaderCode*)setup.m_vertexCode.get(), true);
        defaultVariant.m_pixelShader = DX11PixelShader::Create(device->m_device, (ShaderCode*)setup.m_fragmentCode.get(), true);
        m_pipelineMap[m_defaultVariantHash] = defaultVariant;

        std::string rsName(resourceName.m_text);
        rsName.append("RS");
        m_rasteriserState = DX11RasteriserState::Create(device->m_device, ResourceName(rsName), setup.m_rasterization);

        std::string dsName(resourceName.m_text);
        dsName.append("DS");
        m_depthStencilState = DX11DepthStencilState::Create(device->m_device, ResourceName(dsName), setup.m_depthStencil);

        std::string bsName(resourceName.m_text);
        bsName.append("BS");
        m_blendState = DX11BlendState::Create(device->m_device, ResourceName(bsName), setup.m_defaultBlend, setup.m_perPassBlend);
    }

    ~DX11PipelineState()
    {
        delete m_blendState;
        delete m_depthStencilState;
        delete m_rasteriserState;

        for (const std::pair<PipelineStateVariant::HashType, VariantData>& pair : m_pipelineMap)
        {
            delete pair.second.m_pixelShader;
            delete pair.second.m_vertexShader;
        }
    }

    void Set(Device* device, ID3D11DeviceContext* immediateContext, const PipelineStateVariant& variant)
    {
        const VariantData* variantData;
        VariantHashToData::const_iterator iter = m_pipelineMap.find(variant.m_hash);
        if (iter == m_pipelineMap.end())
        {
            const VariantData& defaultVariantData = m_pipelineMap[m_defaultVariantHash];
            VariantData newVariantData = defaultVariantData;

            ShaderCodeSetup vertSetup = m_defaultVertexCode.get()->GetSetup();
            ShaderCode* vertCode = Device::Get()->Compile(vertSetup, nullptr);
            newVariantData.m_vertexShader = DX11VertexShader::Create(device->m_device, static_cast<ShaderCode*>(vertCode), true);

            ShaderCodeSetup fragSetup = m_defaultFragmentCode.get()->GetSetup();
            fragSetup.AddDefines(variant.m_additionalFragDefines);
            ShaderCode* fragCode = Device::Get()->Compile(fragSetup, nullptr);
            newVariantData.m_pixelShader = DX11PixelShader::Create(device->m_device, static_cast<ShaderCode*>(fragCode), true);

            m_pipelineMap[variant.m_hash] = newVariantData;
            variantData = &m_pipelineMap[variant.m_hash];
        }
        else
        {
            variantData = &iter->second;
        }

        immediateContext->VSSetShader(variantData->m_vertexShader->m_vertexShader, NULL, 0);
        immediateContext->PSSetShader(variantData->m_pixelShader->m_pixelShader, NULL, 0);

        immediateContext->OMSetBlendState(m_blendState->m_state, NULL, 0xffffffff);
        immediateContext->RSSetState(m_rasteriserState->m_state);
        immediateContext->OMSetDepthStencilState(m_depthStencilState->m_state, /*stencilRef*/0); // TODO: stencilRef somehow
        device->SetTopology(m_topology); // TODO: obviously this is a bit weird
    }

private:
    struct VariantData
    {
        DX11VertexShader* m_vertexShader;
        DX11PixelShader* m_pixelShader;
    };
    typedef std::map<PipelineStateVariant::HashType, VariantData> VariantHashToData;
    VariantHashToData m_pipelineMap;
    PipelineStateVariant::HashType m_defaultVariantHash;

    const std::shared_ptr<const ShaderCode>     m_defaultVertexCode;
    const std::shared_ptr<const ShaderCode>     m_defaultFragmentCode;

    DX11RasteriserState* m_rasteriserState;
    DX11DepthStencilState* m_depthStencilState;
    DX11BlendState* m_blendState;
    DeviceTopology m_topology;
};
