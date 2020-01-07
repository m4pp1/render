#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Buffer/StructuredBuffer.h"
#include "RenderAPI/DX11/Derived/Buffer/DX11Buffer.h"

class DX11StructuredBuffer : public StructuredBuffer, public DX11Buffer
{
public:
    ~DX11StructuredBuffer()
    {
        m_shaderResourceView->Release();
    }

    ID3D11ShaderResourceView* m_shaderResourceView; // TODO: bit lame to have to set this outside Create()

    static DX11StructuredBuffer* Create(ID3D11Device* device, const ResourceName& resourceName, const void* data, const UINT num, const UINT stride, const bool isDynamic)
    {
        UINT numBytes = num * stride;
        //UINT paddedNum = (numBytes + 15) & ~15;
        ID3D11Buffer* d3dBuffer = DX11Buffer::CreateD3DBuffer(device, resourceName, D3D11_BIND_SHADER_RESOURCE, D3D11_RESOURCE_MISC_BUFFER_STRUCTURED, data, numBytes, stride, isDynamic);

        if (d3dBuffer)
        {
            DX11StructuredBuffer* deviceBuffer = new DX11StructuredBuffer;
            deviceBuffer->m_d3dBuffer = d3dBuffer;

            return deviceBuffer;
        }

        return NULL;
    }
};
