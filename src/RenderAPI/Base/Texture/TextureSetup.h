#pragma once
#include "stdafx.h"

struct TextureSetup
{
    TextureSetup()
        : m_isCubeMap(false)
        , m_forceLinear(false)
        , m_forceWICLoader(false)
        , m_stripPath(false)
        , m_allowMapRead(false)
        , m_dsReadOnly(false)
    {
    }

    void        Init(const std::string& filename);
    void        InitCubeMap(const std::string& filename); // nb. sets m_isCubeMap, no other Init() function changes it
    void        InitArray(const std::string& name, const std::vector<std::string>& filenames);

    bool        m_isCubeMap;
    bool        m_forceLinear;      // set this for normal maps (otherwise, if USE_SRGB is defined, we will load as SRGB texture)
    bool        m_forceWICLoader;   // hack for witcher exporter, which exports as png files but with dds extension
    bool        m_stripPath;
    bool        m_allowMapRead;
    bool        m_dsReadOnly;

    std::string m_name;
    std::vector<std::string> m_filenames;
};