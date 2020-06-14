#include "stdafx.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Device.h"

Texture::Texture(const std::string& name, uint width, uint height, uint depth, uint numMips, uint numLayers, Type type, uint flags)
    : m_name(name)
    , m_type(type)
    , m_width(width)
    , m_height(height)
    , m_depth(depth)
    , m_numMips(numMips)
    , m_numLayers(numLayers)
    , m_flags(flags)
    , m_refCount(1)
{
}

void Texture::AddRef()
{
    ++m_refCount;
}

uint Texture::Release()
{
    assert(m_refCount);
    return --m_refCount;
}
