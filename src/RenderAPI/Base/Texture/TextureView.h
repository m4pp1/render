// not fully commiting to making this an object yet, it's more a lookup parameter
// but we definitely need to be able to reference specific mip/array ranges of a Texture
// from multiple places
// - Material
// - RenderPass (though really just for Vulkan)
// tbh primarily during setup
// it could morph into a Setup which we then pass to Texture to get a wrapped SRV/RTV
#pragma once
#include "stdafx.h"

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
};
