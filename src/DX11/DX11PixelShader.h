#pragma once
#include "Shader/PixelShader.h"
#include "DX11/DX11ShaderCode.h"
#include "DX11/DX11Debug.h"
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
        DX11ShaderCode* deviceShaderCode = (DX11ShaderCode*)shaderCode;

        assert(deviceShaderCode);
        assert(deviceShaderCode->m_type == ShaderType_Pixel);

        ID3D11PixelShader* dxShader;
        HRESULT hr = device->CreatePixelShader(
            deviceShaderCode->m_blob->GetBufferPointer(),
            deviceShaderCode->m_blob->GetBufferSize(),
            NULL,
            &dxShader);

        if (SUCCEEDED(hr))
        {
            DX11PixelShader* devicePixelShader = new DX11PixelShader;
            devicePixelShader->m_pixelShader = dxShader;
            #ifdef DEBUG_USE_OBJECT_NAMES
            SetDebugObjectName(dxShader, deviceShaderCode->m_description.c_str());
            #endif
            return devicePixelShader;
        }

        assert(false);
        return NULL;
    }
};