#include "stdafx.h"
#include "DemoApplication/SampleConfig.h"
#include "Renderer/Scene/Resources/ResourceParams.h"

bool Sample::Load(const std::string& path, const std::string& name)
{
    m_config.Load(name.c_str());

    for (const ConfigFile::Section& section : m_config.GetSections())
    {
        if (section.m_name == "mesh")
        {
            m_config.SetSection(&section);
            if (const char* file = m_config.Get("file"))
            {
                std::string pathedName = path + "/" + file;
                m_filenames.push_back(pathedName);
            }
        }
    }

    if (m_config.SetSection("main")/* && m_filenames.size()*/)
    {
        if (const char* text = m_config.Get("text"))
            m_description = text;
        else
            m_description = name.substr(0, name.length() - strlen(".sample"));

        if (const char* data = m_config.Get("scale"))
            m_scale = atof(data);

        if (const char* data = m_config.Get("ambient"))
            m_ambient = atof(data);

        if (const char* data = m_config.Get("rot"))
        {
            int n = sscanf_s(data, "%f,%f,%f", &m_rot.x, &m_rot.y, &m_rot.z);
            assert(n == 3);
        }

        if (const char* data = m_config.Get("zoom"))
            m_zoom = atof(data);

        if (char* data = const_cast<char*>(m_config.Get("flags")))
        {
            const char* delimit = ",";
            for (char* token = strtok(data, delimit); token; token = strtok(nullptr, delimit))
            {
                if (!strcmp(token, "NoLights"))
                    m_loadFlags |= ResourceParams::LoadFlags_NoLights;
                else
                    assert(false);
            }
        }

        if (const char* data = m_config.Get("sceneHasLights"))
            m_sceneHasLights = !stricmp(data, "true");

        if (const char* data = m_config.Get("orbit"))
            m_orbitCamera = !stricmp(data, "true");

        if (m_config.SetSection("landscape"))
        {
            // remainder of loading will be done in LandscapeSceneObject
            m_terrainTest = true;
        }

        return true;
    }

    return false;
}
