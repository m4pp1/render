#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/DX11/Derived/Buffer/DX11Buffer.h"
#include "RenderAPI/DX11/Derived/DX11VertexLayout.h"
#include <d3d11.h>

class DX11VertexBuffer : public VertexBuffer, public DX11Buffer
{
public:
    DX11VertexBuffer(const VertexLayoutSetup& vertexLayoutSetup)
        : m_vertexLayoutSetup(vertexLayoutSetup)
    {
    }

    ~DX11VertexBuffer()
    {
        for (const TShaderCodeToLayoutPair pair : m_shaderCodeToLayout)
            delete pair.second;
    }

    UINT GetStride()
    {
        return (UINT)m_vertexLayoutSetup.GetStructSize();
    }

    ID3D11InputLayout* GetLayout(ID3D11Device* device, DX11ShaderCode* shaderCode)
    {
        TShaderCodeToLayoutMap::const_iterator iter = m_shaderCodeToLayout.find(shaderCode);
        if (iter != m_shaderCodeToLayout.end())
            return iter->second->m_layout;

        DX11VertexLayout* layout = DX11VertexLayout::Create(device, m_vertexLayoutSetup, shaderCode);
        m_shaderCodeToLayout[shaderCode] = layout;
        return layout->m_layout;
    }

    static DX11VertexBuffer* Create(ID3D11Device* device, const ResourceName& resourceName, const void* data, const UINT num, const VertexLayoutSetup& layoutSetup, const bool isDynamic)
    {
        UINT numBytes = (UINT)layoutSetup.GetStructSize() * num;

        ID3D11Buffer* d3dBuffer = DX11Buffer::CreateD3DBuffer(device, resourceName, D3D11_BIND_VERTEX_BUFFER, 0, data, numBytes, 0, isDynamic);

        if (d3dBuffer)
        {
            DX11VertexBuffer* deviceBuffer = new DX11VertexBuffer(layoutSetup);
            deviceBuffer->m_d3dBuffer = d3dBuffer;

            return deviceBuffer;
        }

        return NULL;
    }

private:
    const VertexLayoutSetup m_vertexLayoutSetup;

    // under dx11 design, we need a 'view' to a buffer. however, i don't really have anywhere to store that
    // normally you'd 
    // - create the vertex shaderCode
    // - create a VertexLayout from the shaderCode (we need its blob)
    // - store the layout with the vertex buffer
    // then 
    // - when we set the vertex buffer, we also need to set the layout
    // i'm explicitly separating out the view onto the buffer, we'll keep that data in a map and create layouts as we need them
    typedef std::map<DX11ShaderCode*, DX11VertexLayout*> TShaderCodeToLayoutMap;
    typedef std::pair<DX11ShaderCode*, DX11VertexLayout*> TShaderCodeToLayoutPair;
    TShaderCodeToLayoutMap m_shaderCodeToLayout; // strictly if a ShaderCode is unloaded, we should be told
};
