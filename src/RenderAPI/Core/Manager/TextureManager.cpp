#include "stdafx.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Device.h"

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

Texture* TextureManager::InternalLoad(const TextureSetup& setup, int* loadResult)
{
    Texture* existingTexture = FindAndAddRef(setup.m_name);
    if (existingTexture)
        return existingTexture;

    Texture* newTexture = Device::Get()->CreateTexture(setup, loadResult);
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
