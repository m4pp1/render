#include "stdafx.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Device.h"
#include "System/Log.h"

//#define DEBUG_TEXTURE_MANAGER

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

void TextureManager::Register(Texture* texture)
{
    assert(sm_this);
    assert(texture->m_refCount == 1);
    sm_this->m_textures.push_back(texture);

#ifdef DEBUG_TEXTURE_MANAGER
    Log("TextureManager register %p %s\n", texture, texture->GetName().c_str());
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
            AddRef(tex);
            return tex;
        }
    }

    return NULL;
}

Texture* TextureManager::Load(const TextureSetup& setup)
{
    Texture* existingTexture = sm_this->FindAndAddRef(setup.m_name);
    if (existingTexture)
        return existingTexture;

    Texture* newTexture = Device::Get()->CreateTexture(setup);
    return newTexture;
}

void TextureManager::Free(Texture* texture)
{
    TextureList& textures = sm_this->m_textures;

    TextureList::iterator iter = textures.begin();
    while (iter != textures.end())
    {
        Texture* tex = *iter;

        if (tex == texture)
        {
            if (tex->Release() == 0)
            {
                iter = textures.erase(iter);

                #ifdef DEBUG_TEXTURE_MANAGER
                Log("TextureManager unregister %p %s\n", texture, texture->GetName().c_str());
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


static bool IsValidTexture(Texture* texture)
{
    return (texture->GetType() != Texture::StagingWrite &&
        texture->GetType() != Texture::DepthBuffer && // skip until i can shim in an aspect
        texture->GetDepth() == 1 && // 3d textures (eg. tiles)
        texture->GetNumLayers() == 1 && // multi-layer (eg. g_finalSSAO)
        (texture->GetFlags() & Texture::Flag_Present) == 0);
}


Texture* TextureManager::DEBUG_ValidateTexture(Texture* findTexture)
{
    for(Texture* texture : sm_this->m_textures)
        if (texture == findTexture && IsValidTexture(findTexture))
            return texture;

    return DEBUG_GetNext(nullptr);
}


Texture* TextureManager::DEBUG_GetNext(Texture* findTexture)
{
    TextureList& textures = sm_this->m_textures;
    TextureList::const_iterator iter;
    
    if (!findTexture)
        iter = textures.begin();
    else
    {
        iter = std::find(textures.begin(), textures.end(), findTexture);
        assert(iter != textures.end());
    }

    Texture* returnTexture = nullptr;
    while(true)
    {
        // we're looking for the texture after
        ++iter;

        // loop at list end
        if (iter == textures.end())
            iter = textures.begin();

        // we've looped searching the list, return original texture
        if (*iter == findTexture)
        {
            returnTexture = findTexture;
            break;
        }

        // if valid, return it
        Texture* foundTexture = (*iter);
        if (IsValidTexture(foundTexture))
        {
            returnTexture = *iter;
            break;
        }
    }

/* textures like DummyRT are only held by one thing (Vulkan), so this is too dangerous
    if (findTexture)
        Free(findTexture);

    if (returnTexture)
        AddRef(returnTexture);
*/

    return returnTexture;
}
