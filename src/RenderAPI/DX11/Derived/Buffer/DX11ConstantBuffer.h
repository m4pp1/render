#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/DX11/Derived/Buffer/DX11Buffer.h"

class DX11ConstantBuffer : public ConstantBuffer, public DX11Buffer
{
public:
    static DX11ConstantBuffer* Create(ID3D11Device* device, const ResourceName& resourceName, const void* data, const UINT num, const bool isDynamic)
    {
        UINT paddedNum = (num + 15) & ~15;
        ID3D11Buffer* d3dBuffer = DX11Buffer::CreateD3DBuffer(device, resourceName, D3D11_BIND_CONSTANT_BUFFER, 0, data, paddedNum, 0, isDynamic);

        if (d3dBuffer)
        {
            DX11ConstantBuffer* deviceBuffer = new DX11ConstantBuffer;
            deviceBuffer->m_d3dBuffer = d3dBuffer;

            return deviceBuffer;
        }

        return NULL;
    }
};
