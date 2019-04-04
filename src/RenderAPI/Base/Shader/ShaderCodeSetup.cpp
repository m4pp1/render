#include "stdafx.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Device.h"
#include "System/FileSystem.h"

void AddShaderDefineToVector(ShaderDefineVector& defineVector, const std::string& name, const std::string& definition)
{
    ShaderDefine temp;
    temp.name = name;
    temp.definition = definition;
    defineVector.push_back(temp);
}

ShaderCodeSetup::ShaderCodeSetup(const ShaderType type, std::string filename, const bool forceAppPath)
    : m_type(type)
    , m_entryPoint("main")
{
    assert(type < ShaderType::num_ShaderType);
    switch (type)
    {
    case ShaderType_Vert:
        m_profile = "vs_4_0";
        break;
    case ShaderType_Frag:
        m_profile = "ps_4_0";
        break;
    }

    if (forceAppPath)
    {
        m_file = FileSystem::GetAppDataPath().c_str();
        m_file.append("\\");
        m_file.append("Shaders\\");
    }
    m_file.append(filename);
}

void ShaderCodeSetup::AddDefine(LPCSTR name, LPCSTR definition)
{
    AddShaderDefineToVector(m_defines, name, definition);
}

void ShaderCodeSetup::AddTextureDefines(const char* name, const unsigned int uvChannel)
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

void ShaderCodeSetup::AddCommaDelimitedDefinesString(LPCSTR definesString)
{
    // TODO:
}

bool ShaderCodeSetup::HasDefine(const std::string& name) const
{
    for (ShaderDefineVector::const_iterator iter = m_defines.begin(); iter != m_defines.end(); ++iter)
        if (iter->name == name)
            return true;

    return false;
}
