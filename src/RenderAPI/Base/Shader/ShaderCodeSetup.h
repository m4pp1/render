#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Shader/ShaderType.h"

struct ShaderDefine
{
    ShaderDefine(const std::string& _name, const std::string& _definition) { name = _name; definition = _definition; }
    ShaderDefine() {}
    bool operator==(const ShaderDefine& other) const { return name == other.name && definition == other.definition; }

    std::string name;
    std::string definition;
};
typedef std::vector<ShaderDefine> ShaderDefineVector;
void AddShaderDefineToVector(ShaderDefineVector& defineVector, const std::string& name, const std::string& definition);

class ShaderCodeSetup
{
public:
    friend class DX11ShaderCode; // TODO: lame. fixme
    friend class VulkanShaderCode; // as above ;)

    ShaderCodeSetup(const ShaderType type, std::string filename, const bool forceAppPath = true);

    void AddDefine(LPCSTR name, LPCSTR definition);
    void AddTextureDefines(const char* name, const unsigned int uvChannel);
    void AddDefines(const ShaderDefineVector& defineVector);
    void AddCommaDelimitedDefinesString(LPCSTR definesString);

    void SetProfile(LPCSTR profile) { m_profile = profile; }
    void SetEntryPoint(LPCSTR entryPoint) { m_entryPoint = entryPoint; }

    bool HasDefine(const std::string& name) const;

    ShaderDefineVector GetDefines() const { return m_defines; }

protected:
    const ShaderType m_type;
    std::string m_file;
    LPCSTR m_profile;
    LPCSTR m_entryPoint;

    ShaderDefineVector m_defines;
};
