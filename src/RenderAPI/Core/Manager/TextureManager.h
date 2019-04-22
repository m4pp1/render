// current intention is *all* Textures be registered with the TextureManager
// including RenderTargets, DepthBuffers etc
// only the TextureManager will be able to free these (hence making Texture dtor private)

#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"

class Texture;

class TextureManager
{
public:
    friend class Device;

    TextureManager();
    ~TextureManager();

    static Texture* Load(const TextureSetup& setup) { assert(sm_this); return sm_this->InternalLoad(setup); }
    static void AddRef(Texture* texture);
    static void Free(Texture* texture) { assert(sm_this); return sm_this->InternalFree(texture); }

protected:
    static void Register(Texture* texture) { assert(sm_this); sm_this->InternalRegister(texture); } // for Device

private:
    // TODO: probably there is little need to these internal functions, there aren't enough member vars for this to be worthwhile
    void InternalRegister(Texture* texture);
    Texture* InternalLoad(const TextureSetup& setup);
    void InternalFree(Texture* texture);
    Texture* FindAndAddRef(const std::string& name);

private:
    typedef std::list<Texture*> TextureList;

    static TextureManager* sm_this;
    TextureList m_textures;
};