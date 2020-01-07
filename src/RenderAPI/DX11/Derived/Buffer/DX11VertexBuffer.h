#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/DX11/Derived/Buffer/DX11Buffer.h"
#include "RenderAPI/DX11/Derived/DX11VertexLayout.h"
#include <d3d11.h>

class DX11VertexBuffer : public VertexBuffer, public DX11Buffer
{
public:
    ID3D11InputLayout* m_vertexLayout;
    UINT m_stride;

    DX11VertexBuffer(DX11VertexLayout* deviceLayout)
    {
        // copy what we need from the VertexLayout, so it can be immediately freed.
        // this data is used by Device::SetVertexBuffer()
        m_vertexLayout = deviceLayout->m_layout;
        m_vertexLayout->AddRef();
        m_stride = (UINT)deviceLayout->GetStructSize();
    }

    ~DX11VertexBuffer()
    {
        m_vertexLayout->Release();
    }

    static DX11VertexBuffer* Create(ID3D11Device* device, const ResourceName& resourceName, const void* data, const UINT num, VertexLayout* layout, const bool isDynamic)
    {
        DX11VertexLayout* deviceLayout = (DX11VertexLayout*)layout;

        UINT numBytes = (UINT)deviceLayout->GetStructSize() * num;
        ID3D11Buffer* d3dBuffer = DX11Buffer::CreateD3DBuffer(device, resourceName, D3D11_BIND_VERTEX_BUFFER, 0, data, numBytes, 0, isDynamic);

        if (d3dBuffer)
        {
            DX11VertexBuffer* deviceBuffer = new DX11VertexBuffer(deviceLayout);
            deviceBuffer->m_d3dBuffer = d3dBuffer;

            return deviceBuffer;
        }

        return NULL;
    }
};
