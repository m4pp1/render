#pragma once

class ResourceParams
{
public:
    static const unsigned int LoadFlags_Default     = 0;
    static const unsigned int LoadFlags_NoLights    = 1;

    ResourceParams(const int loadFlags)
        : m_loadFlags(loadFlags)
    {
    }

    bool Matches(const ResourceParams& other)
    {
        return m_loadFlags == other.m_loadFlags;
    }

    int m_loadFlags;
};