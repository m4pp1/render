#pragma once
#include "RenderAPI/Base/Shader/VertexShader.h"
#include "RenderAPI/DX11/Derived/DX11ShaderCode.h"
#include <d3d11.h>

class DX11VertexShader : public VertexShader
{
public:
    ID3D11VertexShader* m_vertexShader;

    #ifdef DEBUG_ALLOW_SHADER_REBUILD
    ShaderCodeSetup m_shaderCodeSetup;
    DX11VertexShader(const ShaderCodeSetup& shaderCodeSetup)
        :   m_shaderCodeSetup(shaderCodeSetup)
    {
    }
    #endif

    ~DX11VertexShader()
    {
        m_vertexShader->Release();
    }

    static DX11VertexShader* Create(ID3D11Device* device, ShaderCode* shaderCode, const bool assertOnError)
    {
        DX11ShaderCode* deviceShaderCode = (DX11ShaderCode*)shaderCode;

        assert(deviceShaderCode);
        assert(deviceShaderCode->m_type == ShaderType_Vert);

        ID3D11VertexShader* dxShader;
        HRESULT hr = device->CreateVertexShader(
            deviceShaderCode->m_blob->GetBufferPointer(),
            deviceShaderCode->m_blob->GetBufferSize(),
            NULL,
            &dxShader);

        if (SUCCEEDED(hr))
        {
            #ifdef DEBUG_ALLOW_SHADER_REBUILD
            DX11VertexShader* deviceVertexShader = new DX11VertexShader(deviceShaderCode->m_setup);
            #else
            DX11VertexShader* deviceVertexShader = new DX11VertexShader;
            #endif

            deviceVertexShader->m_vertexShader = dxShader;
            #ifdef DEBUG_USE_OBJECT_NAMES
            SetDebugObjectName(dxShader, deviceShaderCode->m_description.c_str());
            #endif
            return deviceVertexShader;
        }

        if (assertOnError)
            assert(false);

        return NULL;
    }
};