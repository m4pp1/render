#pragma once
#include "stdafx.h"
#include "RenderAPI/DX11/DX11Debug.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "System/Log.h"
#include <d3d11.h>
#include <D3Dcompiler.h>

#pragma comment(lib,"d3dcompiler.lib")

wchar_t* widen(const char* text)
{
    size_t len = strlen(text);
    wchar_t* wide = new wchar_t[len + 1];
    mbstowcs_s(NULL, wide, len + 1, text, len);
    return wide;
}

class DX11ShaderCode : public ShaderCode
{
public:
    ID3DBlob* m_blob;
    ShaderType m_type;
    #ifdef DEBUG_USE_OBJECT_NAMES
    std::string m_description;
    #endif
    
    #ifdef DEBUG_ALLOW_SHADER_REBUILD
    ShaderCodeSetup m_setup;

    DX11ShaderCode(const ShaderCodeSetup setup)
        : m_setup(setup)
    {
    }
    #endif

    ~DX11ShaderCode()
    {
        m_blob->Release();
    }

    static void AddMacros(
        std::vector<D3D_SHADER_MACRO>& outDefines,
        const ShaderDefineVector& inDefines,
        std::string& description)
    {
        for (ShaderDefineVector::const_iterator iter = inDefines.begin(); iter != inDefines.end(); ++iter)
        {
            D3D_SHADER_MACRO data;
            data.Name = iter->name.c_str();
            data.Definition = iter->definition.c_str();
            outDefines.push_back(data);

            #if defined(DEBUG_USE_OBJECT_NAMES) && 0 // TODO: disabled while renderdoc makes window large enough to show whole string (insanely long!)
            description.append("#");
            description.append(data.Name);
            description.append("=");
            description.append(data.Definition);
            #endif
        }
    }

    static DX11ShaderCode* Create(ID3D11Device* device, const ShaderCodeSetup& setup, const ShaderDefineVector& engineDefines, const bool assertOnError)
    {
        if (setup.m_file.c_str() && setup.m_entryPoint)
        {
            UINT flags = D3DCOMPILE_ENABLE_STRICTNESS;

            #if defined( DEBUG ) || defined( _DEBUG )
            flags |= D3DCOMPILE_DEBUG;
            #endif

            std::string description = setup.m_file;

            std::vector<D3D_SHADER_MACRO> allDefines;
            AddMacros(allDefines, setup.m_defines, description);
            AddMacros(allDefines, engineDefines, description);

            D3D_SHADER_MACRO term = { NULL, NULL };
            allDefines.push_back(term);

            wchar_t* wideName = widen(setup.m_file.c_str());

            ID3DBlob* shaderBlob = nullptr;
            ID3DBlob* errorBlob = nullptr;
            HRESULT hr = D3DCompileFromFile(
                wideName,
                &allDefines[0],
                D3D_COMPILE_STANDARD_FILE_INCLUDE,
                setup.m_entryPoint,
                setup.m_profile,
                flags,
                0,
                &shaderBlob,
                &errorBlob);

            delete[] wideName;

            if (FAILED(hr))
            {
                if (errorBlob)
                {
                    Log("%s\n", (char*)errorBlob->GetBufferPointer());
                    errorBlob->Release();
                }

                if (shaderBlob)
                    shaderBlob->Release();
            }
            else
            {
                #ifdef DEBUG_ALLOW_SHADER_REBUILD
                DX11ShaderCode* shader = new DX11ShaderCode(setup);
                #else
                DX11ShaderCode* shader = new DX11ShaderCode;
                #endif

                shader->m_type = setup.m_type;
                shader->m_blob = shaderBlob;

                #ifdef DEBUG_USE_OBJECT_NAMES
                shader->m_description = description;
                #endif

                if (errorBlob)
                    errorBlob->Release();

                return shader;
            }
        }

        if (assertOnError)
            assert(false);

        return NULL;
    }
};