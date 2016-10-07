#pragma once
#include "stdafx.h"
#include "Buffer/VertexBuffer.h"
#include "DX11/DX11VertexLayout.h"
#include <d3d11.h>

class DX11VertexBuffer : public VertexBuffer
{
public:
    ID3D11Buffer* m_vertexBuffer;

    DX11VertexBuffer(DX11VertexLayout* deviceLayout)
        : VertexBuffer(deviceLayout)
    {
        deviceLayout->m_layout->AddRef();
    }

    ~DX11VertexBuffer()
    {
        DX11VertexLayout* deviceLayout = (DX11VertexLayout*)m_layout;
        deviceLayout->m_layout->Release();
        m_vertexBuffer->Release();
    }

    static DX11VertexBuffer* Create(ID3D11Device* device, const void* data, const UINT num, VertexLayout* layout, const bool isDynamic)
    {
        DX11VertexLayout* deviceLayout = (DX11VertexLayout*)layout;

        // Fill in a buffer description.
        D3D11_BUFFER_DESC bufferDesc;
        bufferDesc.Usage = D3D11_USAGE_IMMUTABLE; //D3D11_USAGE_DEFAULT;
        bufferDesc.ByteWidth = deviceLayout->m_structSize * num;
        bufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        bufferDesc.CPUAccessFlags = 0;
        bufferDesc.MiscFlags = 0;
        bufferDesc.StructureByteStride = deviceLayout->m_structSize;

        if (isDynamic)
        {
            bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
            bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        }

        // Fill in the subresource data.
        D3D11_SUBRESOURCE_DATA InitData;
        InitData.pSysMem = data;
        InitData.SysMemPitch = 0;
        InitData.SysMemSlicePitch = 0;

        // Create the vertex buffer.
        ID3D11Buffer* dxVertexBuffer;
        HRESULT hr = device->CreateBuffer(&bufferDesc, &InitData, &dxVertexBuffer);

        if (SUCCEEDED(hr))
        {
            DX11VertexBuffer* deviceVertexBuffer = new DX11VertexBuffer(deviceLayout);
            deviceVertexBuffer->m_layout = deviceLayout;
            deviceVertexBuffer->m_vertexBuffer = dxVertexBuffer;

            return deviceVertexBuffer;
        }

        assert(false);
        return NULL;
    }
};
