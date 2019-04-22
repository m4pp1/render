#include "stdafx.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Device.h"
#include "System/Log.h"

#define DEBUG_TEXTURE_MANAGER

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

void TextureManager::InternalRegister(Texture* texture)
{
    assert(texture->m_refCount == 1);
    m_textures.push_back(texture);

#ifdef DEBUG_TEXTURE_MANAGER
    Log("TextureManager register %08x %s\n", texture, texture->GetName().c_str());
#endif
}

void TextureManager::AddRef(Texture* texture)
{
    assert(sm_this);
    texture->AddRef();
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

Texture* TextureManager::InternalLoad(const TextureSetup& setup)
{
    Texture* existingTexture = FindAndAddRef(setup.m_name);
    if (existingTexture)
        return existingTexture;

    Texture* newTexture = Device::Get()->CreateTexture(setup);
    InternalRegister(newTexture);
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

                #ifdef DEBUG_TEXTURE_MANAGER
                Log("TextureManager unregister %08x %s\n", texture, texture->GetName().c_str());
                #endif

                delete tex;
            }
            return;
        }
        else
        {
            ++iter;
        }
    }

    assertm(false, "TextureManager tried to free a texture which was not registered");
}
