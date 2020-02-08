#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/DX11/Derived/DX11ShaderCode.h"
#include <d3d11.h>

// semantics: https://msdn.microsoft.com/en-us/library/windows/desktop/bb509647(v=vs.85).aspx
class DX11VertexLayout
{
public:
    ID3D11InputLayout* m_layout;
    size_t m_structSize;

    DX11VertexLayout(const size_t structSize)
        : m_structSize(structSize)
    {
    }

    ~DX11VertexLayout()
    {
        m_layout->Release();
    }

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
            nullptr,            // Semantic_Padding
        };
        assert(ARRAYSIZE(elementNames) == VertexLayoutSetup::num_Semantic);

        const struct Format
        {
            DXGI_FORMAT format;
            UINT        bytes;  // this duplicates VertexLayoutSetup::GetBytesForFormat()
        } formats[] =
        {
            { DXGI_FORMAT_R32G32_FLOAT,         2 * 4 },    // Format_Float2
            { DXGI_FORMAT_R32G32B32_FLOAT,      3 * 4 },    // Format_Float3
            { DXGI_FORMAT_R32G32B32A32_FLOAT,   4 * 4 },    // Format_Float4
            { DXGI_FORMAT_R10G10B10A2_UNORM,    4     },    // Format_XYZ10W2
            { DXGI_FORMAT_R8G8B8A8_UNORM,       4     },    // Format_Byte4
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
            if (iter->m_semantic != VertexLayoutSetup::Semantic_Padding)
            {
                dstElement.SemanticName = elementNames[iter->m_semantic];
                dstElement.SemanticIndex = iter->m_semanticIndex;
                dstElement.Format = format.format;
                dstElement.InputSlot = 0;
                dstElement.AlignedByteOffset = offset;
                dstElement.InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
                dstElement.InstanceDataStepRate = 0;

                dstLayout.push_back(dstElement);
            }
            offset += format.bytes;
        }

        assert(offset == setup.GetStructSize());

        ID3D11InputLayout* inputLayout;
        DX11ShaderCode* deviceShaderCode = (DX11ShaderCode*)vertexShaderCode;

        HRESULT hRes = device->CreateInputLayout(
            &dstLayout[0],
            (UINT)dstLayout.size(),
            deviceShaderCode->m_blob->GetBufferPointer(),
            deviceShaderCode->m_blob->GetBufferSize(),
            &inputLayout);

        assert(hRes == S_OK);

        DX11VertexLayout* deviceLayout = new DX11VertexLayout(offset);
        deviceLayout->m_layout = inputLayout;
        return deviceLayout;
    }
};

