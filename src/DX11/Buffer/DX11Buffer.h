#pragma once
#include "stdafx.h"
#include "DX11/DX11Debug.h"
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
    static ID3D11Buffer* CreateD3DBuffer(ID3D11Device* device, const ResourceName& resourceName, const UINT bindFlags, const void* data, const UINT numBytes, const bool isDynamic)
    {
        // Fill in a buffer description.
        D3D11_BUFFER_DESC bufferDesc;
        bufferDesc.Usage = D3D11_USAGE_IMMUTABLE;
        bufferDesc.ByteWidth = numBytes;
        bufferDesc.BindFlags = bindFlags;
        bufferDesc.CPUAccessFlags = 0;
        bufferDesc.MiscFlags = 0;
        bufferDesc.StructureByteStride = 0;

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
        ID3D11Buffer* dxConstantBuffer = NULL;
        HRESULT hr = device->CreateBuffer(&bufferDesc, data ? &InitData : NULL, &dxConstantBuffer);
        assert(SUCCEEDED(hr));

        #ifdef DEBUG_USE_OBJECT_NAMES
        SetDebugObjectName(dxConstantBuffer, resourceName.m_text);
        #endif

        return dxConstantBuffer;
    }
};

// helper for internal usage
template<typename T> struct ConstantBufferMapHelper
{
public:
    ConstantBufferMapHelper(ID3D11DeviceContext* context, ConstantBuffer* constantBuffer)
        : m_context(context)
    {
        DX11ConstantBuffer* deviceConstantBuffer = (DX11ConstantBuffer*)constantBuffer;
        m_d3dConstantBuffer = deviceConstantBuffer->m_d3dBuffer;
    }

    T* Map()
    {
        m_context->Map(m_d3dConstantBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &m_subResource);
        return (T*)m_subResource.pData;
    }

    void Unmap()
    {
        m_context->Unmap(m_d3dConstantBuffer, 0);
    }

    void SetVertex(const UINT slot)
    {
        m_context->VSSetConstantBuffers(slot, 1, &m_d3dConstantBuffer);
    }

    void SetPixel(const UINT slot)
    {
        m_context->PSSetConstantBuffers(slot, 1, &m_d3dConstantBuffer);
    }

    ID3D11DeviceContext* m_context;
    ID3D11Buffer* m_d3dConstantBuffer;
    T* m_data;
    D3D11_MAPPED_SUBRESOURCE m_subResource;
};
