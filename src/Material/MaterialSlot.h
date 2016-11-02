#pragma once
#include "stdafx.h"

struct TextureSetup;
class Texture;
class TextureSampler;

class MaterialSlot
{
public:
    MaterialSlot() : m_texture(NULL) {}
    ~MaterialSlot() { Free(); }

    void Init(const TextureSetup& setup);
    void Free();

    const MaterialSlot* Get() const { return (m_texture != NULL) ? this : NULL; }

    Texture* m_texture;
    TextureSampler* m_sampler;
    unsigned int m_uvChannel;
};
