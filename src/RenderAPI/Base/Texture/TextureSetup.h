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
        , m_stencilRead(false)
    {
    }

    // copy ctor to cope with lack of shared_ptr<> in MaterialSetup
    TextureSetup(const TextureSetup& other)
        : m_isCubeMap(other.m_isCubeMap)
        , m_forceLinear(other.m_forceLinear)
        , m_forceWICLoader(other.m_forceWICLoader)
        , m_stripPath(other.m_stripPath)
        , m_allowMapRead(other.m_allowMapRead)
        , m_dsReadOnly(other.m_dsReadOnly)
        , m_stencilRead(other.m_stencilRead)
        , m_name(other.m_name)
        , m_filenames(other.m_filenames)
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
    bool        m_stencilRead; // TODO: extend to aspect? (remember: TextureSetups are used as part of a material, the texture may already exist in which case these can be Views onto it)

    std::string m_name;
    std::vector<std::string> m_filenames;
};