#pragma once
#include "RenderAPI/Base/Shader/PixelShader.h"
#include "RenderAPI/DX11/Derived/DX11ShaderCode.h"
#include "RenderAPI/DX11/DX11Debug.h"
#include <d3d11.h>

class DX11PixelShader : public PixelShader
{
public:
    ID3D11PixelShader* m_pixelShader;

    #ifdef DEBUG_ALLOW_SHADER_REBUILD
    ShaderCodeSetup m_shaderCodeSetup;
    DX11PixelShader(const ShaderCodeSetup& shaderCodeSetup)
        : m_shaderCodeSetup(shaderCodeSetup)
    {
    }
    #endif

    ~DX11PixelShader()
    {
        m_pixelShader->Release();
    }

    static DX11PixelShader* Create(ID3D11Device* device, ShaderCode* shaderCode, const bool assertOnError)
    {
        DX11ShaderCode* deviceShaderCode = (DX11ShaderCode*)shaderCode;

        assert(deviceShaderCode);
        assert(deviceShaderCode->m_type == ShaderType_Frag);

        ID3D11PixelShader* dxShader;
        HRESULT hr = device->CreatePixelShader(
            deviceShaderCode->m_blob->GetBufferPointer(),
            deviceShaderCode->m_blob->GetBufferSize(),
            NULL,
            &dxShader);

        if (SUCCEEDED(hr))
        {
            #ifdef DEBUG_ALLOW_SHADER_REBUILD
            DX11PixelShader* devicePixelShader = new DX11PixelShader(deviceShaderCode->GetSetup());
            #else
            DX11PixelShader* devicePixelShader = new DX11PixelShader;
            #endif

            devicePixelShader->m_pixelShader = dxShader;
            #ifdef DEBUG_USE_OBJECT_NAMES
            SetDebugObjectName(dxShader, deviceShaderCode->m_description.c_str());
            #endif
            return devicePixelShader;
        }

        if (assertOnError)
            assert(false);

        return NULL;
    }
};