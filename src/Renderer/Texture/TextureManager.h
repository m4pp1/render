#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"

class Texture;

class TextureManager
{
public:
    TextureManager();
    ~TextureManager();

    static Texture* Load(const TextureSetup& setup, int* loadResult = NULL) { assert(sm_this); return sm_this->InternalLoad(setup, loadResult); }
    static void Free(Texture* texture) { assert(sm_this); return sm_this->InternalFree(texture); }

private:
    Texture* InternalLoad(const TextureSetup& setup, int* loadResult);
    void InternalFree(Texture* texture);
    Texture* FindAndAddRef(const std::string& name);

private:
    typedef std::list<Texture*> TextureList;

    static TextureManager* sm_this;
    TextureList m_textures;
};