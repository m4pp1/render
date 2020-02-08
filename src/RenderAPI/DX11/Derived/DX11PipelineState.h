// holds ALL state previously managed in separate state components
// (which are now legacy, other than their use here)
// deliberately not in the State/ subdir, as hopefully that can go when this is completed
#pragma once
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/DX11/Derived/State/DX11BlendState.h"
#include "RenderAPI/DX11/Derived/State/DX11DepthStencilState.h"
#include "RenderAPI/DX11/Derived/State/DX11RasteriserState.h"
#include "RenderAPI/DX11/Derived/DX11VertexShader.h"
#include "RenderAPI/DX11/Derived/DX11PixelShader.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"

class DX11PipelineState : public PipelineState
{
public:
    // TODO: overrideLightingConfig
    DX11PipelineState(
        Device* device,
        const ResourceName& resourceName,
        const PipelineStateSetup& setup)
        : m_name(resourceName)
        , m_topology(setup.m_topology)
        , m_defaultVertCode(std::shared_ptr<ShaderCode>(device->Compile(setup.m_vertCodeSetup)))
        , m_defaultFragCode(std::shared_ptr<ShaderCode>(device->Compile(setup.m_fragCodeSetup)))
        , m_depthStencilStateSetup(setup.m_depthStencil)
        , m_rasteriserStateSetup(setup.m_rasterisation)
    {
        ID3D11Device* dxDevice = gDX11.m_device;

        VariantData defaultVariant;
        defaultVariant.m_vertShader = DX11VertexShader::Create(dxDevice, (DX11ShaderCode*)m_defaultVertCode.get(), true);
        defaultVariant.m_fragShader = DX11PixelShader::Create (dxDevice, (DX11ShaderCode*)m_defaultFragCode.get(), true);

        ResourceName rsName(resourceName);
        rsName.append("RS");
        defaultVariant.m_rasteriserState = DX11RasteriserState::Create(dxDevice, rsName, setup.m_rasterisation);

        ResourceName dsName(resourceName);
        dsName.append("DS");
        defaultVariant.m_depthStencilState = DX11DepthStencilState::Create(dxDevice, dsName, setup.m_depthStencil);

        ResourceName bsName(resourceName);
        bsName.append("BS");
        m_blendState = DX11BlendState::Create(dxDevice, bsName, setup.m_defaultBlend, setup.m_perPassBlend);

        m_pipelineMap[PipelineStateVariantStack::DefaultHash] = defaultVariant;
    }

    ~DX11PipelineState()
    {
        delete m_blendState;

        for (const std::pair<PipelineStateVariantStack::HashType, VariantData>& pair : m_pipelineMap)
        {
            delete pair.second.m_fragShader;
            delete pair.second.m_vertShader;
            delete pair.second.m_depthStencilState;
            delete pair.second.m_rasteriserState;
        }
    }

    DX11VertexShader* Set(Device* device, ID3D11DeviceContext* immediateContext, const PipelineStateVariantStack& variantStack)
    {
        ID3D11Device* dxDevice = gDX11.m_device;

        const PipelineStateVariantStack::HashType hash = variantStack.GetHash();
        const PipelineStateVariant& variant = variantStack.GetData();

        const VariantData* variantData;
        VariantHashToData::const_iterator iter = m_pipelineMap.find(hash);
        if (iter == m_pipelineMap.end())
        {
            const VariantData& defaultVariantData = m_pipelineMap[PipelineStateVariantStack::DefaultHash];
            VariantData newVariantData = defaultVariantData;

            ShaderCodeSetup vertSetup = m_defaultVertCode.get()->GetSetup();
            vertSetup.AddDefines(variant.m_additionalDefines[ShaderType_Vert]);
            DX11ShaderCode* vertCode = static_cast<DX11ShaderCode*>(Device::Get()->Compile(vertSetup, nullptr));
            newVariantData.m_vertShader = DX11VertexShader::Create(dxDevice, vertCode, true);

            ShaderCodeSetup fragSetup = m_defaultFragCode.get()->GetSetup();
            fragSetup.AddDefines(variant.m_additionalDefines[ShaderType_Frag]);
            DX11ShaderCode* fragCode = static_cast<DX11ShaderCode*>(Device::Get()->Compile(fragSetup, nullptr));
            newVariantData.m_fragShader = DX11PixelShader::Create(dxDevice, fragCode, true);

            DepthStencilStateSetup depthStencilSetup(m_depthStencilStateSetup);
            if (variant.m_setStencilWrite)
                depthStencilSetup.m_stencilWrite = true;
            #ifdef DEBUG_USE_OBJECT_NAMES
            ResourceName dsName(std::string(m_name.m_text) + "DS");
            #else
            ResourceName dsName("");
            #endif
            newVariantData.m_depthStencilState = DX11DepthStencilState::Create(dxDevice, dsName, depthStencilSetup);

            RasteriserStateSetup rasteriserStateSetup(m_rasteriserStateSetup);
            if (variant.m_forceWireframe)
                rasteriserStateSetup.m_wireframe = true;
            #ifdef DEBUG_USE_OBJECT_NAMES
            ResourceName rsName(std::string(m_name.m_text) + "RS");
            #else
            ResourceName rsName("");
            #endif
            newVariantData.m_rasteriserState = DX11RasteriserState::Create(dxDevice, rsName, rasteriserStateSetup);

            m_pipelineMap[hash] = newVariantData;
            variantData = &m_pipelineMap[hash];
        }
        else
        {
            variantData = &iter->second;
        }

        immediateContext->VSSetShader(variantData->m_vertShader->m_vertexShader, NULL, 0);
        immediateContext->PSSetShader(variantData->m_fragShader->m_pixelShader, NULL, 0);

        immediateContext->OMSetBlendState(m_blendState->m_state, NULL, 0xffffffff);
        immediateContext->RSSetState(variantData->m_rasteriserState->m_state);
        immediateContext->OMSetDepthStencilState(variantData->m_depthStencilState->m_state, variantData->m_depthStencilState->m_refVal);

        D3D_PRIMITIVE_TOPOLOGY dxTopology = D3D_PRIMITIVE_TOPOLOGY_UNDEFINED;
        switch (m_topology)
        {
        case DeviceTopology_Points:   dxTopology = D3D_PRIMITIVE_TOPOLOGY_POINTLIST;      break;
        case DeviceTopology_TriList:  dxTopology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;   break;
        case DeviceTopology_TriStrip: dxTopology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;  break;
        case DeviceTopology_LineList: dxTopology = D3D_PRIMITIVE_TOPOLOGY_LINELIST;       break;
        default:                      assert(0);                                          break;
        }
        immediateContext->IASetPrimitiveTopology(dxTopology);

        return variantData->m_vertShader;
    }

    ID3D11ShaderReflection* Reflect(const ShaderType shaderType) const // remember to Release() returned pointer
    {
        const std::shared_ptr<const ShaderCode> sharedCode = (shaderType == ShaderType_Vert) ? m_defaultVertCode : m_defaultFragCode;
        const ShaderCode* code = sharedCode.get();
        const DX11ShaderCode* deviceCode = static_cast<const DX11ShaderCode*>(code);
        ID3DBlob* blob = deviceCode->m_blob;

        ID3D11ShaderReflection* pReflector = NULL;
        D3DReflect(blob->GetBufferPointer(), blob->GetBufferSize(), IID_ID3D11ShaderReflection, (void**)&pReflector);
        assert(pReflector);
        return pReflector;
    }

private:
    struct VariantData
    {
        DX11VertexShader* m_vertShader;
        DX11PixelShader*  m_fragShader;
        DX11DepthStencilState* m_depthStencilState;
        DX11RasteriserState* m_rasteriserState;
    };
    typedef std::map<PipelineStateVariantStack::HashType, VariantData> VariantHashToData;
    VariantHashToData m_pipelineMap;

    // note: we (kinda) need to preserve the code so
    // - when creating variants we have the original ShaderCode's ShaderCodeSetup to get defines from
    // - so Reflect() has something to read
    // i think in both cases we could actually get them from the map[DefaultHash]
    // we probably do need to build something just to sanity check the code nice and early, defaultVariant should suffice though
    const std::shared_ptr<const ShaderCode>     m_defaultVertCode;
    const std::shared_ptr<const ShaderCode>     m_defaultFragCode;
    const DepthStencilStateSetup                m_depthStencilStateSetup;
    const RasteriserStateSetup                  m_rasteriserStateSetup;

    ResourceName m_name;
    DX11BlendState* m_blendState;
    DeviceTopology m_topology;
};
