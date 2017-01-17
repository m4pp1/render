#pragma once
#include "stdafx.h"

class Texture;

class TextureManager
{
public:
    TextureManager();
    ~TextureManager();

    static Texture* Load(const std::string& name, const bool isCubeMap, const bool forceLinear) { assert(sm_this); return sm_this->InternalLoad(name, isCubeMap, forceLinear); }
    static void Free(Texture* texture) { assert(sm_this); return sm_this->InternalFree(texture); }

private:
    Texture* InternalLoad(const std::string& name, const bool isCubeMap, const bool forceLinear);
    void InternalFree(Texture* texture);

private:
    typedef std::list<Texture*> TextureList;

    static TextureManager* sm_this;
    TextureList m_textures;
};