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
            if (const char* file = section.GetValue("file"))
            {
                std::string pathedName = path + "/" + file;
                m_filenames.push_back(pathedName);
            }
        }
    }

    if (const ConfigFile::Section* main = m_config.GetSection("main"))
    {
        if (const char* text = main->GetValue("text"))
            m_description = text;
        else
            m_description = name.substr(0, name.length() - strlen(".sample"));

        if (const char* data = main->GetValue("scale"))
            m_scale = atof(data);

        if (const char* data = main->GetValue("ambient"))
            m_ambient = atof(data);

        if (const char* data = main->GetValue("rot"))
        {
            int n = sscanf(data, "%f,%f,%f", &m_rot.x, &m_rot.y, &m_rot.z);
            assert(n == 3);
        }

        if (const char* data = main->GetValue("zoom"))
            m_zoom = atof(data);

        if (char* data = const_cast<char*>(main->GetValue("flags")))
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

        if (const char* data = main->GetValue("sceneHasLights"))
            m_sceneHasLights = !_stricmp(data, "true");

        if (const char* data = main->GetValue("orbit"))
            m_orbitCamera = !_stricmp(data, "true");

        if (m_config.GetSection("landscape"))
        {
            // remainder of loading will be done in LandscapeSceneObject
            m_terrainTest = true;
        }

        if (m_config.GetSection("world"))
        {
            m_worldTest = true;
        }

        return true;
    }

    return false;
}
