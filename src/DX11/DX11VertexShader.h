#pragma once
#include "Shader/VertexShader.h"
#include "Shader/ShaderCode.h"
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
        assert(shaderCode);
        assert(shaderCode->GetType() == ShaderCode::Vertex);

        ID3D11VertexShader* dxShader;
        HRESULT hr = device->CreateVertexShader(
            shaderCode->GetBufferPointer(),
            shaderCode->GetBufferSize(),
            NULL,
            &dxShader);

        if (SUCCEEDED(hr))
        {
            DX11VertexShader* deviceVertexShader = new DX11VertexShader;
            deviceVertexShader->m_vertexShader = dxShader;
            return deviceVertexShader;
        }

        assert(false);
        return NULL;
    }
};