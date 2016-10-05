#include "stdafx.h"
#include "Texture/TextureManager.h"
#include "Texture/Texture.h"
#include "Device.h"

TextureManager* TextureManager::sm_this = NULL;

TextureManager::TextureManager()
{
    assert(sm_this == NULL);
    sm_this = this;
}

TextureManager::~TextureManager()
{
    for (TextureList::iterator iter = m_textures.begin(); iter != m_textures.end(); ++iter)
    {
        Texture* mat = *iter;

        Free(mat);
    }

    assert(sm_this);
    sm_this = NULL;
}

Texture* TextureManager::InternalLoad(const std::string& name)
{
    for (TextureList::iterator iter = m_textures.begin(); iter != m_textures.end(); ++iter)
    {
        Texture* tex = *iter;

        if (tex->GetName() == name)
        {
            tex->AddRef();
            return tex;
        }
    }

    return Device::Get()->CreateTexture(name);
}

void TextureManager::InternalFree(Texture* texture)
{
    TextureList::iterator iter = m_textures.begin();
    while (iter != m_textures.end())
    {
        Texture* tex = *iter;

        if (tex == texture && tex->Release() == 1)
        {
            iter = m_textures.erase(iter);
        }
        else
        {
            ++iter;
        }
    }
}
