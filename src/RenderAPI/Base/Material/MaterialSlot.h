#pragma once
#include "stdafx.h"

/* LEGACY
struct MaterialTextureSetup;
class Texture;
class TextureSampler;

enum MaterialSlotID
{
    MaterialSlotID_Diffuse0 = 0,
    MaterialSlotID_Normal0,
    MaterialSlotID_Specular0,
    MaterialSlotID_Height0,
    MaterialSlotID_Reflect0,
    MaterialSlotID_DetailNormal0,
    MaterialSlotID_DetailNormal1,
    MaterialSlotID_DetailNormal2,

    num_MaterialSlotID
};

class MaterialSlotData
{
public:
    MaterialSlotData() : m_texture(NULL) {}
    ~MaterialSlotData() { Free(); }

    void Init(const MaterialTextureSetup& setup);
    void Free();

    const MaterialSlotData* Get() const { return (m_texture != NULL) ? this : NULL; }

    Texture* m_texture;
    TextureSampler* m_sampler;
    unsigned int m_uvChannel;
    bool m_isX2Bias;
};
*/