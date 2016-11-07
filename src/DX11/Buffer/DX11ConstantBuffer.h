#pragma once
#include "stdafx.h"
#include "Buffer/ConstantBuffer.h"
#include "DX11/Buffer/DX11Buffer.h"

class DX11ConstantBuffer : public ConstantBuffer, public DX11Buffer
{
public:
    static DX11ConstantBuffer* Create(ID3D11Device* device, const ResourceName& resourceName, const void* data, const UINT num, const bool isDynamic)
    {
        UINT paddedNum = (num + 15) & ~15;
        ID3D11Buffer* d3dBuffer = DX11Buffer::CreateD3DBuffer(device, resourceName, D3D11_BIND_CONSTANT_BUFFER, data, paddedNum, isDynamic);

        if (d3dBuffer)
        {
            DX11ConstantBuffer* deviceBuffer = new DX11ConstantBuffer;
            deviceBuffer->m_d3dBuffer = d3dBuffer;

            return deviceBuffer;
        }

        return NULL;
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
