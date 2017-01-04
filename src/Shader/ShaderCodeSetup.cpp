#include "stdafx.h"
#include "Shader/ShaderCode.h"
#include "Device.h"
#include "FileSystem.h"

ShaderCodeSetup::ShaderCodeSetup(const ShaderType type, std::string filename, const bool forceAppPath)
    : m_type(type)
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

    if (forceAppPath)
    {
        m_file = FileSystem::GetAppDataPath().c_str();
        m_file.append("\\");
    }
    m_file.append(filename);
}

void ShaderCodeSetup::AddDefine(LPCSTR name, LPCSTR definition)
{
    Define temp;
    temp.name = name;
    temp.definition = definition;
    m_defines.push_back(temp);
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

void ShaderCodeSetup::AddLightingDefines()
{
    bool hasLightingDefine = false;
    for (DefineVector::const_iterator iter = m_defines.begin(); iter != m_defines.end(); ++iter)
        if (iter->name == "LIGHTING")
            hasLightingDefine = true;

    if (hasLightingDefine)
    {
        // apply engine-wide defines
        #ifdef DEFERRED_LIGHTING
        AddDefine("DEFERRED_LIGHTING", "1");
        #endif

        #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
        AddDefine("DEFERRED_LIGHTING_DEBUG_POS_BUFFER", "1");
        #endif
    }
    // else we'll assume it's something to be done after lighting (eg. debug rendering)
}
