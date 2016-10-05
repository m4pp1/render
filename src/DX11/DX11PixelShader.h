#pragma once
#include "Shader/PixelShader.h"
#include "Shader/ShaderCode.h"
#include <d3d11.h>

class DX11PixelShader : public PixelShader
{
public:
    ID3D11PixelShader* m_pixelShader;

    ~DX11PixelShader()
    {
        m_pixelShader->Release();
    }

    static PixelShader* Create(ID3D11Device* device, ShaderCode* shaderCode)
    {
        assert(shaderCode);
        assert(shaderCode->GetType() == ShaderCode::Pixel);

        ID3D11PixelShader* dxShader;
        HRESULT hr = device->CreatePixelShader(
            shaderCode->GetBufferPointer(),
            shaderCode->GetBufferSize(),
            NULL,
            &dxShader);

        if (SUCCEEDED(hr))
        {
            DX11PixelShader* devicePixelShader = new DX11PixelShader;
            devicePixelShader->m_pixelShader = dxShader;
            return devicePixelShader;
        }

        assert(false);
        return NULL;
    }
};