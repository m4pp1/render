#pragma once
#include "stdafx.h"
#include "Buffer/ConstantBuffer.h"
#include <d3d11.h>

class DX11ConstantBuffer : public ConstantBuffer
{
public:
    ID3D11Buffer* m_constantBuffer;

    ~DX11ConstantBuffer()
    {
        m_constantBuffer->Release();
    }

    static DX11ConstantBuffer* Create(ID3D11Device* device, const void* data, const UINT num, const bool isDynamic)
    {
        UINT paddedNum = (num + 15) & ~15;

        // Fill in a buffer description.
        D3D11_BUFFER_DESC bufferDesc;
        bufferDesc.Usage = D3D11_USAGE_DEFAULT;
        bufferDesc.ByteWidth = paddedNum;
        bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        bufferDesc.CPUAccessFlags = 0;
        bufferDesc.MiscFlags = 0;
        bufferDesc.StructureByteStride = 0;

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
        ID3D11Buffer* dxConstantBuffer;
        HRESULT hr = device->CreateBuffer(&bufferDesc, data ? &InitData : NULL, &dxConstantBuffer);

        if (SUCCEEDED(hr))
        {
            DX11ConstantBuffer* deviceConstantBuffer = new DX11ConstantBuffer;
            deviceConstantBuffer->m_constantBuffer = dxConstantBuffer;

            return deviceConstantBuffer;
        }

        assert(false);
        return NULL;
    }
};
#pragma once
