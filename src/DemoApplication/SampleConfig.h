#pragma once
#include "stdafx.h"
#include "System/ConfigFile.h"

struct Sample
{
    Sample(const char* description, const char* firstFilename = nullptr, float scale = 1.0f, int loadFlags = 0)
        : m_description(description)
        , m_scale(scale)
        , m_loadFlags(loadFlags)
        , m_rot(0, 0, 0)
        , m_ambient(0.2f)
        , m_terrainTest(false)
        , m_worldTest(false)
    {
        if (firstFilename)
            m_filenames.push_back(firstFilename);
    }
    bool Load(const std::string& path, const std::string& name);

    void AddFile(const char* filename)
    {
        m_filenames.push_back(filename);
    }

    ConfigFile m_config;

    std::string m_description;
    bool m_terrainTest; // TODO: ideally we'd have smoe kind of sample hierarchy instead, eg. MeshSample
    bool m_worldTest;   // 
    std::vector<std::string> m_filenames;
    float m_scale;
    int m_loadFlags;
    float m_zoom = 1.0f;
    glm::vec3 m_rot;
    bool m_sceneHasLights = false;
    bool m_orbitCamera = true;
    float m_ambient;
};
