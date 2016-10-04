#pragma once
#include "stdafx.h"

class Texture;

class TextureManager
{
public:
    TextureManager();
    ~TextureManager();

    static Texture* Load(const std::string& name) { assert(sm_this); return sm_this->InternalLoad(name); }
    static void Free(Texture* texture) { assert(sm_this); return sm_this->InternalFree(texture); }

private:
    Texture* InternalLoad(const std::string& name);
    void InternalFree(Texture* texture);

private:
    typedef std::list<Texture*> TextureList;

    static TextureManager* sm_this;
    TextureList m_textures;
};