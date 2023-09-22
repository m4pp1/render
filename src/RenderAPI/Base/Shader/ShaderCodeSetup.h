#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Shader/ShaderType.h"
#include "System/crc32.h"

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

enum class ShaderModel // https://en.wikipedia.org/wiki/High-Level_Shader_Language#Shader_model_comparison
{
    SM_4, // eg. "ps_4_0"
    SM_5, // eg. "ps_5_0"

    SM_Default = SM_4, // this could easily become internal, but it's convenient if things need it for default parameters, eg. GraphBuilderLegacy.h's VertShaderData
};

struct ShaderCodeSetup
{
    ShaderCodeSetup(const ShaderType type, std::string filename, const ShaderDefineVector* defineVector = nullptr, const bool forceAppPath = true);
    ShaderCodeSetup() {}

    void AddDefine(const char* name, const char* value);
    void AddDefines(const ShaderDefineVector& defineVector);
    void AddCommaDelimitedDefinesString(const char* definesString);
    bool HasDefine(const std::string& name) const;

    const char* GetBaseName() { return &m_filename[m_pathLength]; }

    void CRC(RollingCRC& crc) const
    {
        crc.Add(m_type);
        crc.Add(m_filename);
        crc.Add(m_shaderModel);
        crc.Add(m_entryPoint);
        for (const ShaderDefine& define : m_defines)
        {
            crc.Add(define.name);
            crc.Add(define.value);
        }
    }

    ShaderType m_type;
    std::string m_filename;
    size_t m_pathLength; // store the length, rather than a char*, so we can safely copy this class without a copy ctor
    ShaderModel m_shaderModel;
    const char* m_entryPoint;
    ShaderDefineVector m_defines;
};
