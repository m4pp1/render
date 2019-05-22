// (quite deliberately) pretty much a DX11ConstantBuffer
#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Buffer/BoneMatrices.h"
#include "RenderAPI/DX11/Buffer/DX11Buffer.h"

class DX11BoneMatrices : public BoneMatrices, public DX11Buffer
{
public:
    static DX11BoneMatrices* Create(ID3D11Device* device, const ResourceName& resourceName, const size_t numMatrices)
    {
        ID3D11Buffer* d3dBuffer = DX11Buffer::CreateD3DBuffer(device, resourceName, D3D11_BIND_CONSTANT_BUFFER, nullptr, (UINT)(numMatrices * sizeof(DirectX::XMMATRIX)), true);

        if (d3dBuffer)
        {
            DX11BoneMatrices* deviceBuffer = new DX11BoneMatrices;
            deviceBuffer->m_d3dBuffer = d3dBuffer;

            return deviceBuffer;
        }

        return NULL;
    }
};