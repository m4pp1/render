// not fully commiting to making this an object yet, it's more a lookup parameter
// but we definitely need to be able to reference specific mip/array ranges of a Texture
// from multiple places
// - Material
// - RenderPass (though really just for Vulkan)
// tbh primarily during setup
// it could morph into a Setup which we then pass to Texture to get a wrapped SRV/RTV
#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Texture/Texture.h" // this isn't strictly necessary, but without it ParseToRange() can't be inline

class Texture;

struct TextureViewData
{
    bool operator==(const TextureViewData& other) const
    {
        return m_key == other.m_key;
    }
    bool operator<(const TextureViewData& other) const
    {
        return m_key < other.m_key;
    }

    static const uint32_t MaxMips  = 16;
    static const uint32_t MaxArray = 16;

    static const uint32_t AllMips  = -1; // TODO: need to use this in all places
    static const uint32_t AllArray = -1; //       will allow us to rework this into a union, giving faster map lookups

    union
    {
        struct
        {
            uint32_t    m_mipSlice;
            uint32_t    m_arrayIndex;
        };
        uint64_t        m_key;
    };

    // beware: output includes -1 so isn't suitable for for loops
    // if we want to translate it to those, we have to add a dependency on Texture (or add a cpp function)
    void ParseToWildcard(uint32_t& baseMip, uint32_t& numMips, uint32_t& baseLayer, uint32_t& numLayers) const
    {
        baseMip = (m_mipSlice == -1) ? 0 : m_mipSlice;
        numMips = (m_mipSlice == -1) ? (UINT)-1 : 1;

        baseLayer = (m_arrayIndex == -1) ? 0 : m_arrayIndex;
        numLayers = (m_arrayIndex == -1) ? (UINT)-1 : 1;
    }

    void ParseToRange(const uint32_t textureNumMips, const int textureNumArray, uint32_t& baseMip, uint32_t& numMips, uint32_t& baseLayer, uint32_t& numLayers) const
    {
        ParseToWildcard(baseMip, numMips, baseLayer, numLayers);

        if (numMips == TextureViewData::AllMips)
            numMips = textureNumMips;
        if (numLayers == TextureViewData::AllArray)
            numLayers = textureNumArray;
    }

    void ParseToRange(const Texture* texture, uint32_t& baseMip, uint32_t& numMips, uint32_t& baseLayer, uint32_t& numLayers) const
    {
        ParseToRange(texture->GetNumMips(), texture->GetNumArray(), baseMip, numMips, baseLayer, numLayers);
    }
};
