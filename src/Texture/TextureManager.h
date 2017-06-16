#pragma once
#include "stdafx.h"

class Texture;

class TextureManager
{
public:
    TextureManager();
    ~TextureManager();

    static Texture* Load(const std::string& name, const bool isCubeMap, const bool forceLinear, const bool forceWICLoader = false, const bool stripPath = true) { assert(sm_this); return sm_this->InternalLoad(name, isCubeMap, forceLinear, forceWICLoader, stripPath); }
    static void Free(Texture* texture) { assert(sm_this); return sm_this->InternalFree(texture); }

private:
    Texture* InternalLoad(const std::string& name, const bool isCubeMap, const bool forceLinear, const bool forceWICLoader, const bool stripPath);
    void InternalFree(Texture* texture);

private:
    typedef std::list<Texture*> TextureList;

    static TextureManager* sm_this;
    TextureList m_textures;
};