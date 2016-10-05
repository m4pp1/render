#include "stdafx.h"
#include <d3dcommon.h>
#pragma once

class ShaderCode
{
public:
    enum Type
    {
        Vertex,
        Pixel,

        Num
    };

    class Setup
    {
    public:
        friend class ShaderCode;

        Setup(const ShaderCode::Type type, LPCWSTR file)
            :   m_type(type)
            ,   m_file(file)
            ,   m_entryPoint("main")
        {
            assert(type < Type::Num);
            switch (type)
            {
            case Vertex:
                m_profile = "vs_4_0";
                break;
            case Pixel:
                m_profile = "ps_4_0";
            }
        }

        // NOTE: currently we don't allocate storage for values
        void AddDefine(LPCSTR name, LPCSTR definition)
        {
            D3D_SHADER_MACRO temp;
            temp.Name = name;
            temp.Definition = definition;
            m_defines.push_back(temp);
        }

        void SetProfile(LPCSTR profile) { m_profile = profile; }
        void SetEntryPoint(LPCSTR entryPoint) { m_entryPoint = entryPoint; }

    private:
        const ShaderCode::Type m_type;
        LPCWSTR m_file;
        LPCSTR m_profile;
        LPCSTR m_entryPoint;
        std::vector<D3D_SHADER_MACRO> m_defines;
    };

    static ShaderCode* Compile(const Setup& setup);
    ~ShaderCode();

    LPVOID GetBufferPointer(void) { assert(m_blob);  return m_blob->GetBufferPointer(); }
    SIZE_T GetBufferSize(void) { assert(m_blob); return m_blob->GetBufferSize(); }
    Type GetType() { return m_type;  }

private:
    ShaderCode(Type type, ID3DBlob* blob);
    ShaderCode(const ShaderCode&);

    Type m_type;
    ID3DBlob* m_blob;
};
