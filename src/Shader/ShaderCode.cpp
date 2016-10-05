#include "stdafx.h"
#include "Shader/ShaderCode.h"

#include <D3Dcompiler.h>
#pragma comment(lib,"d3dcompiler.lib")

ShaderCode* ShaderCode::Compile(const Setup& setup)
{
    ShaderCode* shader = NULL;

    if (setup.m_file && setup.m_entryPoint)
    {
        UINT flags = D3DCOMPILE_ENABLE_STRICTNESS;

        #if defined( DEBUG ) || defined( _DEBUG )
        flags |= D3DCOMPILE_DEBUG;
        #endif

        std::vector<D3D_SHADER_MACRO> defines(setup.m_defines);
        D3D_SHADER_MACRO term = { NULL, NULL };
        defines.push_back(term);

        ID3DBlob* shaderBlob = nullptr;
        ID3DBlob* errorBlob = nullptr;
        HRESULT hr = D3DCompileFromFile(
            setup.m_file,
            &defines[0],
            D3D_COMPILE_STANDARD_FILE_INCLUDE,
            setup.m_entryPoint, 
            setup.m_profile,
            flags, 
            0, 
            &shaderBlob, 
            &errorBlob);

        if (FAILED(hr))
        {
            if (errorBlob)
            {
                OutputDebugStringA((char*)errorBlob->GetBufferPointer());
                errorBlob->Release();
            }

            if (shaderBlob)
                shaderBlob->Release();
        }
        else
        {
            shader = new ShaderCode(setup.m_type, shaderBlob);

            if (errorBlob)
                errorBlob->Release();
        }
    }

    assert(shader);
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
