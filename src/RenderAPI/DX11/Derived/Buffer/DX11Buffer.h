#pragma once
#include "stdafx.h"
#include "RenderAPI/DX11/DX11Debug.h"
#include <d3d11.h>

class DX11Buffer
{
public:
    ID3D11Buffer* m_d3dBuffer;

    ~DX11Buffer()
    {
        m_d3dBuffer->Release();
    }

    // NOTE: this helper creates the underlying ID3D11Buffer buffer, NOT a DX11Buffer
    static ID3D11Buffer* CreateD3DBuffer(ID3D11Device* device, const ResourceName& resourceName, const UINT bindFlags, const UINT miscFlags, const void* data, const UINT numBytes, const UINT stride, const bool isDynamic)
    {
        // Fill in a buffer description.
        D3D11_BUFFER_DESC bufferDesc;
        bufferDesc.Usage = D3D11_USAGE_IMMUTABLE;
        bufferDesc.ByteWidth = numBytes;
        bufferDesc.BindFlags = bindFlags;
        bufferDesc.CPUAccessFlags = 0;
        bufferDesc.MiscFlags = miscFlags;
        bufferDesc.StructureByteStride = stride;

        if (isDynamic)
        {
            bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
            bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        }
        else
        {
            assert(data); // non-dynamic buffer created, but no data supplied
        }

        // Fill in the subresource data.
        D3D11_SUBRESOURCE_DATA InitData;
        InitData.pSysMem = data;
        InitData.SysMemPitch = 0;
        InitData.SysMemSlicePitch = 0;

        // Create the vertex buffer.
        ID3D11Buffer* dxBuffer = NULL;
        HRESULT hr = device->CreateBuffer(&bufferDesc, data ? &InitData : NULL, &dxBuffer);
        assert(SUCCEEDED(hr));

        #ifdef DEBUG_USE_OBJECT_NAMES
        SetDebugObjectName(dxBuffer, resourceName.m_text);
        #endif

        return dxBuffer;
    }
};
