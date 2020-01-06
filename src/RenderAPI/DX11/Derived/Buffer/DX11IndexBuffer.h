#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Buffer/IndexBuffer.h"
#include "RenderAPI/DX11/Derived/Buffer/DX11Buffer.h"

class DX11IndexBuffer : public IndexBuffer, public DX11Buffer
{
public:
    static DX11IndexBuffer* Create(ID3D11Device* device, const ResourceName& resourceName, const void* data, const UINT num)
    {
        UINT numBytes = sizeof(UINT32) * num;
        ID3D11Buffer* d3dBuffer = DX11Buffer::CreateD3DBuffer(device, resourceName, D3D11_BIND_INDEX_BUFFER, 0, data, numBytes, 0, false);

        if (d3dBuffer)
        {
            DX11IndexBuffer* deviceBuffer = new DX11IndexBuffer;
            deviceBuffer->m_d3dBuffer = d3dBuffer;

            return deviceBuffer;
        }

        return NULL;
    }
};
