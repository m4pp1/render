#pragma once
#include "stdafx.h"

enum ShaderType
{
    ShaderType_Vertex,
    ShaderType_Pixel,

    num_ShaderType
};

class ShaderCodeSetup
{
public:
    friend class DX11ShaderCode; // TODO: lame. fixme

    ShaderCodeSetup(const ShaderType type, LPCWSTR file)
        : m_type(type)
        , m_file(file)
        , m_entryPoint("main")
    {
        assert(type < ShaderType::num_ShaderType);
        switch (type)
        {
        case ShaderType_Vertex:
            m_profile = "vs_4_0";
            break;
        case ShaderType_Pixel:
            m_profile = "ps_4_0";
            break;
        }
    }

    void AddDefine(LPCSTR name, LPCSTR definition)
    {
        Define temp;
        temp.name = name;
        temp.definition = definition;
        m_defines.push_back(temp);
    }

    void AddTextureDefines(const char* name, const unsigned int uvChannel)
    {
        AddDefine(name, "1");

        {
            char coordName[64];
            char coordValue[64];

            sprintf_s(coordName, "%s_TEXCOORD", name);
            sprintf_s(coordValue, "Input.vTexCoord%d", uvChannel);
            AddDefine(coordName, coordValue);
        }

        {
            char usedText[64];
            sprintf_s(usedText, "HAS_UV_CHANNEL_%d", uvChannel);
            AddDefine(usedText, "1");
        }
    }

    void SetProfile(LPCSTR profile) { m_profile = profile; }
    void SetEntryPoint(LPCSTR entryPoint) { m_entryPoint = entryPoint; }

protected:
    const ShaderType m_type;
    LPCWSTR m_file;
    LPCSTR m_profile;
    LPCSTR m_entryPoint;

    struct Define
    {
        std::string name;
        std::string definition;
    };
    typedef std::vector<Define> DefineVector;

    DefineVector m_defines;
};
