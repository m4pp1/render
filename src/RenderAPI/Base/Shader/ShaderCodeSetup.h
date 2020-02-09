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

struct ShaderCodeSetup
{
    ShaderCodeSetup(const ShaderType type, std::string filename, const ShaderDefineVector* defineVector = nullptr, const bool forceAppPath = true);

    // clunky hack for VulkanPipelineStateVariantData
    enum WooYay { SekritCode };
    ShaderCodeSetup(WooYay yay) {}

    void AddDefine(LPCSTR name, LPCSTR value);
    void AddDefines(const ShaderDefineVector& defineVector);
    void AddCommaDelimitedDefinesString(LPCSTR definesString);
    bool HasDefine(const std::string& name) const;

    void CRC(RollingCRC& crc) const
    {
        crc.Add(m_type);
        crc.Add(m_filename);
        crc.Add(m_profile);
        crc.Add(m_entryPoint);
        for (const ShaderDefine& define : m_defines)
        {
            crc.Add(define.name);
            crc.Add(define.value);
        }
    }

    ShaderType m_type;
    std::string m_filename;
    LPCSTR m_profile;
    LPCSTR m_entryPoint;
    ShaderDefineVector m_defines;
};
