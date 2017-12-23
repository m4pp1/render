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
    assert(m_textures.size() == 0); // should all be freed by this point

    assert(sm_this);
    sm_this = NULL;
}

Texture* TextureManager::FindAndAddRef(const std::string& name)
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

    return NULL;
}

Texture* TextureManager::InternalLoad(const std::string& name, const bool isCubeMap, const bool forceLinear, const bool forceWICLoader, const bool stripPath)
{
    Texture* existingTexture = FindAndAddRef(name);
    if (existingTexture)
        return existingTexture;

    Texture* newTexture = Device::Get()->CreateTexture(name, isCubeMap, forceLinear, forceWICLoader, stripPath);
    m_textures.push_back(newTexture);
    return newTexture;
}

Texture* TextureManager::InternalLoadArray(const std::string& name, const std::vector<std::string>& filenames, const bool forceLinear, const bool forceWICLoader, const bool stripPath)
{
    Texture* existingTexture = FindAndAddRef(name);
    if (existingTexture)
        return existingTexture;

    Texture* newTexture = Device::Get()->CreateTextureArray(name, filenames, false, forceLinear, forceWICLoader, stripPath);
    m_textures.push_back(newTexture);
    return newTexture;
}

void TextureManager::InternalFree(Texture* texture)
{
    TextureList::iterator iter = m_textures.begin();
    while (iter != m_textures.end())
    {
        Texture* tex = *iter;

        if (tex == texture)
        {
            if (tex->Release() == 0)
            {
                iter = m_textures.erase(iter);
                delete tex;
            }
            break;
        }
        else
        {
            ++iter;
        }
    }
}
