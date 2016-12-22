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

    ShaderCodeSetup(const ShaderType type, std::string filename, const bool forceAppPath = true);

    void AddDefine(LPCSTR name, LPCSTR definition);
    void AddTextureDefines(const char* name, const unsigned int uvChannel);
    void AddLightingDefines(); // clunky?

    void SetProfile(LPCSTR profile) { m_profile = profile; }
    void SetEntryPoint(LPCSTR entryPoint) { m_entryPoint = entryPoint; }

protected:
    const ShaderType m_type;
    std::string m_file;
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
