#pragma once
#include "stdafx.h"
#include "Buffer/VertexLayout.h"
#include "Buffer/VertexLayoutSetup.h"
#include "DX11/DX11ShaderCode.h"
#include <d3d11.h>

class DX11VertexLayout : public VertexLayout
{
public:
    ID3D11InputLayout* m_layout;
    UINT m_structSize;

    ~DX11VertexLayout()
    {
        m_layout->Release();
    }

    virtual size_t GetStructSize() const { return m_structSize; }

    static DX11VertexLayout* Create(ID3D11Device* device, const VertexLayoutSetup& setup, class ShaderCode* vertexShaderCode)
    {
        std::vector<D3D11_INPUT_ELEMENT_DESC> dstLayout;

        const char* elementNames[] =
        {
            "POSITION",         // Semantic_Position
            "TEXCOORD",         // Semantic_TexCoord
            "NORMAL",           // Semantic_Normal
            "BINORMAL",         // Semantic_BiNormal,
            "TANGENT",          // Semantic_Tangent,
            "COLOR",            // Semantic_Colour
            "BLENDINDICES",     // Semantic_BlendIndices
            "BLENDWEIGHT",      // Semantic_BlendWeight
        };
        assert(ARRAYSIZE(elementNames) == VertexLayoutSetup::num_Semantic);

        const struct Format
        {
            DXGI_FORMAT format;
            UINT        bytes;
        } formats[] =
        {
            { DXGI_FORMAT_R32G32_FLOAT,         2 * 4 },    // Format_Float2
            { DXGI_FORMAT_R32G32B32_FLOAT,      3 * 4 },    // Format_Float3
            { DXGI_FORMAT_R32G32B32A32_FLOAT,   4 * 4 },    // Format_Float4
        };
        assert(ARRAYSIZE(formats) == VertexLayoutSetup::num_Format);

        const VertexLayoutSetup::ElementVector& srcElements = setup.GetElements();
        UINT offset = 0;
        for (VertexLayoutSetup::ElementVector::const_iterator iter = srcElements.begin(); iter != srcElements.end(); ++iter)
        {
            D3D11_INPUT_ELEMENT_DESC dstElement;
            const Format& format = formats[iter->m_format];
            assert(iter->m_format < VertexLayoutSetup::num_Format);
            assert(iter->m_semantic < VertexLayoutSetup::num_Semantic);
            dstElement.SemanticName = elementNames[iter->m_semantic];
            dstElement.SemanticIndex = iter->m_semanticIndex;
            dstElement.Format = format.format;
            dstElement.InputSlot = 0;
            dstElement.AlignedByteOffset = offset;
            dstElement.InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
            dstElement.InstanceDataStepRate = 0;
            offset += format.bytes;
            dstLayout.push_back(dstElement);
        }

        ID3D11InputLayout* inputLayout;
        DX11ShaderCode* deviceShaderCode = (DX11ShaderCode*)vertexShaderCode;

        HRESULT hRes = device->CreateInputLayout(
            &dstLayout[0],
            (UINT)dstLayout.size(),
            deviceShaderCode->m_blob->GetBufferPointer(),
            deviceShaderCode->m_blob->GetBufferSize(),
            &inputLayout);

        assert(hRes == S_OK);

        DX11VertexLayout* deviceLayout = new DX11VertexLayout;
        deviceLayout->m_layout = inputLayout;
        deviceLayout->m_structSize = offset;
        return deviceLayout;
    }
};

