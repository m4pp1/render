#include "stdafx.h"
#include "Texture/Texture.h"
#include "Device.h"

Texture::Texture(const std::string& name)
    :   m_name(name)
    ,   m_refCount(1)
{
    std::wstring wName;
    wName.assign(name.begin(), name.end()); // thanks http://blog.mijalko.com/2008/06/convert-stdstring-to-stdwstring.html
    m_view = Device::Get()->LoadTexture(wName.c_str()); // weird use of Device? easier than passing it through loads of code
}

Texture::~Texture()
{
    m_view->Release();
}

void Texture::AddRef()
{
    ++m_refCount;
}

ULONG Texture::Release()
{
    assert(m_refCount);
    return --m_refCount;
}
