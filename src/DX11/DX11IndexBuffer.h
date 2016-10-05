#pragma once
#include "stdafx.h"
#include "Buffer/IndexBuffer.h"
#include <d3d11.h>

class DX11IndexBuffer : public IndexBuffer
{
public:
    ID3D11Buffer* m_indexBuffer;

    ~DX11IndexBuffer()
    {
        m_indexBuffer->Release();
    }

    static DX11IndexBuffer* Create(ID3D11Device* device, const void* data, const UINT num)
    {
        // Fill in a buffer description.
        D3D11_BUFFER_DESC bufferDesc;
        bufferDesc.Usage = D3D11_USAGE_DEFAULT;
        bufferDesc.ByteWidth = sizeof(UINT32) * num;
        bufferDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
        bufferDesc.CPUAccessFlags = 0;
        bufferDesc.MiscFlags = 0;
        bufferDesc.StructureByteStride = 0;

        // Fill in the subresource data.
        D3D11_SUBRESOURCE_DATA InitData;
        InitData.pSysMem = data;
        InitData.SysMemPitch = 0;
        InitData.SysMemSlicePitch = 0;

        // Create the vertex buffer.
        ID3D11Buffer* dxIndexBuffer;
        HRESULT hr = device->CreateBuffer(&bufferDesc, &InitData, &dxIndexBuffer);

        if (SUCCEEDED(hr))
        {
            DX11IndexBuffer* deviceIndexBuffer = new DX11IndexBuffer;
            deviceIndexBuffer->m_indexBuffer = dxIndexBuffer;

            return deviceIndexBuffer;
        }

        assert(false);
        return NULL;
    }
};
