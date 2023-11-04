#include "stdafx.h"
#include "DemoApplication/SampleConfig.h"
#include "Renderer/Scene/Resources/ResourceParams.h"
#include "Maths/MiscGLM.h"

bool Sample::Load(const std::string& path, const std::string& name)
{
    m_config.Load(name.c_str());

    for (const ConfigFile::Section& section : m_config.GetSections())
        if (section.m_name == "mesh")
            AddMesh(path, section);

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

        if (const char* data = main->GetValue("stripTexturePaths"))
            if (!_stricmp(data, "true"))
                m_loadFlags |= ResourceParams::LoadFlags_StripTexturePaths;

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

void Sample::AddMesh(const std::string& path, const ConfigFile::Section& section)
{
    const char* file = section.GetValue("rootfile");
    std::string fullname;

    if (file)
        fullname = file;
    else if (file = section.GetValue("file"))
        fullname = path + "/" + file;

    if (fullname.size())
    {
        Mesh mesh;

        mesh.m_filename = fullname;

        glm::vec3 pos = glm::vec3(0);
        float scale = 1.0f;

        if (const char* data = section.GetValue("pos"))
        {
            int n = sscanf(data, "%f,%f,%f", &pos.x, &pos.y, &pos.z);
            assert(n == 3);
        }

        if (const char* data = section.GetValue("scale"))
            scale = atof(data);

        glm::matrix scaleMtx = glm::scale(glm::vec3(scale));
        mesh.m_matrix = glm::mul(scaleMtx, glm::translate(pos));

        if (const char* data = section.GetValue("cull"))
            mesh.m_cull = atof(data);

        if (const char* data = section.GetValue("fade"))
            mesh.m_fade = atof(data);

        // storing animations as (repeatable) keys as part of the mesh, rather than separate sections, anambiguously couples them
        for (const ConfigFile::KeyValue& keyValue : section.m_keys)
        {
            if (keyValue.m_key == "anim") // TODO: startsWith, then use format anim.walk=file
            {
                mesh.m_anim.push_back(path + "/" + keyValue.m_value);
            }
        }

        m_meshes.push_back(mesh);
    }
}
