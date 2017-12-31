#pragma once
#include "stdafx.h"

struct TextureSetup
{
    TextureSetup()
        : m_isCubeMap(false)
        , m_forceLinear(false)
        , m_forceWICLoader(false)
    {
    }

    void        Init(const std::string& filename);
    void        Init(const std::string& name, const std::vector<std::string>& filenames);

    bool        m_isCubeMap;
    bool        m_forceLinear;      // otherwise if USE_SRGB is defined, we will load as SRGB texture
    bool        m_forceWICLoader;   // hack for witcher exporter, which exports as png files but with dds extension

    std::string m_name;
    std::vector<std::string> m_filenames;
};