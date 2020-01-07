#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Shader/ShaderType.h"

struct ShaderDefine
{
    ShaderDefine(const std::string& _name, const std::string& _definition) { name = _name; value = _definition; }
    ShaderDefine() {}
    bool operator==(const ShaderDefine& other) const { return name == other.name && value == other.value; }

    std::string name;
    std::string value;
};
typedef std::vector<ShaderDefine> ShaderDefineVector;
void AddShaderDefineToVector(ShaderDefineVector& defineVector, const std::string& name, const std::string& value);

struct ShaderCodeSetup
{
    ShaderCodeSetup(const ShaderType type, std::string filename, const ShaderDefineVector* defineVector = nullptr, const bool forceAppPath = true);

    void AddDefine(LPCSTR name, LPCSTR value);
    void AddDefines(const ShaderDefineVector& defineVector);
    void AddCommaDelimitedDefinesString(LPCSTR definesString);
    bool HasDefine(const std::string& name) const;

    const ShaderType m_type;
    std::string m_filename;
    LPCSTR m_profile;
    LPCSTR m_entryPoint;
    ShaderDefineVector m_defines;
};
