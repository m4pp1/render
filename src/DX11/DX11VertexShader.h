#pragma once
#include "Shader/VertexShader.h"
#include "DX11/DX11ShaderCode.h"
#include <d3d11.h>

class DX11VertexShader : public VertexShader
{
public:
    ID3D11VertexShader* m_vertexShader;

    ~DX11VertexShader()
    {
        m_vertexShader->Release();
    }

    static VertexShader* Create(ID3D11Device* device, ShaderCode* shaderCode)
    {
        DX11ShaderCode* deviceShaderCode = (DX11ShaderCode*)shaderCode;

        assert(deviceShaderCode);
        assert(deviceShaderCode->m_type == ShaderType_Vertex);

        ID3D11VertexShader* dxShader;
        HRESULT hr = device->CreateVertexShader(
            deviceShaderCode->m_blob->GetBufferPointer(),
            deviceShaderCode->m_blob->GetBufferSize(),
            NULL,
            &dxShader);

        if (SUCCEEDED(hr))
        {
            DX11VertexShader* deviceVertexShader = new DX11VertexShader;
            deviceVertexShader->m_vertexShader = dxShader;
            #ifdef DEBUG_USE_OBJECT_NAMES
            SetDebugObjectName(dxShader, deviceShaderCode->m_description.c_str());
            #endif
            return deviceVertexShader;
        }

        assert(false);
        return NULL;
    }
};