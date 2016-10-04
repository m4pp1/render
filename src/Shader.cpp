#include "stdafx.h"
#include "Shader.h"

#include <D3Dcompiler.h>
#pragma comment(lib,"d3dcompiler.lib")

ShaderCode* ShaderCode::Compile(const ShaderCode::Type type, LPCWSTR file, LPCSTR entryPoint)
{
    ShaderCode* shader = NULL;

    if (file && entryPoint)
    {
        UINT flags = D3DCOMPILE_ENABLE_STRICTNESS;

#if defined( DEBUG ) || defined( _DEBUG )
        flags |= D3DCOMPILE_DEBUG;
#endif

        const D3D_SHADER_MACRO defines[] =
        {
            "EXAMPLE_DEFINE", "1",
            NULL, NULL
        };

        static LPCSTR profiles[] =
        {
            "vs_4_0", // Vertex
            "ps_4_0", // Pixel
        };
        assert(type < Type::Num);

        ID3DBlob* shaderBlob = nullptr;
        ID3DBlob* errorBlob = nullptr;
        HRESULT hr = D3DCompileFromFile(file, defines, D3D_COMPILE_STANDARD_FILE_INCLUDE,
            entryPoint, profiles[type],
            flags, 0, &shaderBlob, &errorBlob);

        if (FAILED(hr))
        {
            if (errorBlob)
            {
                OutputDebugStringA((char*)errorBlob->GetBufferPointer());
                errorBlob->Release();
            }

            if (shaderBlob)
                shaderBlob->Release();

            return NULL;
        }

        shader = new ShaderCode(type, shaderBlob);

        if (errorBlob)
            errorBlob->Release();
    }

    return shader;
}

ShaderCode::ShaderCode(Type type, ID3DBlob* blob)
    :   m_type(type)
    ,   m_blob(blob)
{
}

ShaderCode::~ShaderCode()
{
    m_blob->Release();
}
