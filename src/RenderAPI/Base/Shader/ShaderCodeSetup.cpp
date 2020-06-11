#include "stdafx.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Device.h"
#include "System/FileSystem.h"

void AddShaderDefineToVector(ShaderDefineVector& defineVector, const std::string& name, const std::string& value)
{
    ShaderDefine temp;
    temp.name = name;
    temp.value = value;
    defineVector.push_back(temp);
}

ShaderCodeSetup::ShaderCodeSetup(const ShaderType type, std::string filename, const ShaderDefineVector* defineVector, const bool forceAppPath)
    : m_type(type)
    , m_entryPoint("main")
    , m_pathLength(0)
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
    default:
        assert(false);
        break;
    }

    if (forceAppPath)
    {
        m_filename = FileSystem::GetAppDataPath().c_str();
#ifdef ANDROID
        // TODO: replace with a 'join' method in the filesystem (\ vs /)
        // capitalisation inconsistency isn't good
        // equally we have inconsistent path terminator (none vs /)
        // seems kinda weird assets/ isn't in the path
        m_filename.append("shaders/");
#else
        m_filename.append("\\");
        m_filename.append("Shaders\\");
#endif
        m_pathLength = m_filename.size();
    }
    m_filename.append(filename);

    if (defineVector)
        AddDefines(*defineVector);
}

void ShaderCodeSetup::AddDefine(LPCSTR name, LPCSTR value)
{
    AddShaderDefineToVector(m_defines, name, value);
}

void ShaderCodeSetup::AddDefines(const ShaderDefineVector& defineVector)
{
    for (const ShaderDefine& define : defineVector)
        m_defines.push_back(define);
}

void ShaderCodeSetup::AddCommaDelimitedDefinesString(LPCSTR definesString)
{
    for (const char* token = definesString; token;)
    {
        const char* next = strchr(token, ',');
        size_t length = next ? next - token : strlen(token);
        if (next)
            next++;

        if (length)
        {
            char* pairBuffer = new char[length + 1];
#ifdef _WINDOWS // TODO: review ms usage
            strncpy_s(pairBuffer, length + 1, token, length);
#else
            strncpy(pairBuffer, token, length);
#endif
            pairBuffer[length] = 0;

            const char* name = pairBuffer;
            const char* value = "";

            char* equals = strchr(pairBuffer, '=');
            if (equals)
            {
                *equals = 0;
                value = equals + 1;
            }

            AddDefine(name, value);

            delete[] pairBuffer;
        }

        token = next;
    }
}

bool ShaderCodeSetup::HasDefine(const std::string& name) const
{
    for (ShaderDefineVector::const_iterator iter = m_defines.begin(); iter != m_defines.end(); ++iter)
        if (iter->name == name)
            return true;

    return false;
}
