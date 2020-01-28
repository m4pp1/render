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
        return
            m_mipSlice == other.m_mipSlice &&
            m_arrayIndex == other.m_arrayIndex;
    }
    bool operator<(const TextureViewData& other) const
    {
        if (m_mipSlice < other.m_mipSlice)
            return true;
        else if (m_mipSlice > other.m_mipSlice)
            return false;
     
        return m_arrayIndex < other.m_arrayIndex;
    }

    uint32_t    m_mipSlice;     // -1 means all
    uint32_t    m_arrayIndex;   // -1 means all
};
