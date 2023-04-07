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
    TextureViewData()
    {
        // tbh this is a fairly weird default, you'd expect all mips and layers, per MaterialTextureSetup ctor 
        // and Pass::AdditionalTransition::InitViewData()
        // and Vulkan::Shadow_Attach()
        m_key = 0;
    }

    bool operator==(const TextureViewData& other) const
    {
        return m_key == other.m_key;
    }
    bool operator<(const TextureViewData& other) const
    {
        return m_key < other.m_key;
    }

    static const int8_t MaxMips   = 16;
    static const int8_t MaxLayers = 16;

    static const int8_t AllMips   = -1;
    static const int8_t AllLayers = -1;

    static const int8_t Flag_StencilRead = 0x01;
    static const int8_t Flag_Force2D     = 0x02;

    union
    {
        struct
        {
            int8_t      m_mipIndex;
            int8_t      m_layerIndex;
            int8_t      m_flags;
            int8_t      m_unused;
        };
        uint64_t        m_key;
    };

    // beware: output includes -1 so isn't suitable for for loops, use a ParseToRange() function instead
    void ParseToWildcard(uint32_t& baseMip, uint32_t& numMips, uint32_t& baseLayer, uint32_t& numLayers) const
    {
        baseMip = (m_mipIndex == -1) ? 0 : m_mipIndex;
        numMips = (m_mipIndex == -1) ? (uint)-1 : 1;

        baseLayer = (m_layerIndex == -1) ? 0 : m_layerIndex;
        numLayers = (m_layerIndex == -1) ? (uint)-1 : 1;
    }

    void ParseToRange(const uint32_t textureNumMips, const int textureNumLayers, uint32_t& baseMip, uint32_t& numMips, uint32_t& baseLayer, uint32_t& numLayers) const
    {
        ParseToWildcard(baseMip, numMips, baseLayer, numLayers);

        if (numMips == TextureViewData::AllMips)
            numMips = textureNumMips;
        if (numLayers == TextureViewData::AllLayers)
            numLayers = textureNumLayers;
    }

    void ParseToRange(const Texture* texture, uint32_t& baseMip, uint32_t& numMips, uint32_t& baseLayer, uint32_t& numLayers) const
    {
        ParseToRange(texture->GetNumMips(), texture->GetNumLayers(), baseMip, numMips, baseLayer, numLayers);
    }
};
