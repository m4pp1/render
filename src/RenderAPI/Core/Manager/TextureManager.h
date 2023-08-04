// - current intention is *all* Textures be registered with the TextureManager
//   including RenderTargets, DepthBuffers etc
// - only the TextureManager will be able to free these (hence making Texture dtor private)

#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"

class Texture;

class TextureManager
{
public:
    friend class DX11Texture;
    friend class VulkanTexture;
    friend class DebugGraphNode; // texture viewer

    TextureManager();
    ~TextureManager();

    static Texture* Load(const TextureSetup& setup);
    static void AddRef(Texture* texture);
    static void Free(Texture* texture);

protected:
    static void Register(Texture* texture); // for *Texture
    static Texture* DEBUG_ValidateTexture(Texture* findTexture);
    static Texture* DEBUG_GetNext(Texture* findTexture);

private:
    Texture* FindAndAddRef(const std::string& name);

private:
    typedef std::list<Texture*> TextureList;

    static TextureManager* sm_this;
    TextureList m_textures;
};