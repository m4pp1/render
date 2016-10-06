#include "stdafx.h"
#include "Material/Material.h"
#include "Texture/Texture.h"
#include "Texture/TextureSampler.h"
#include "Texture/TextureManager.h"
#include "Device.h"
#include "Contrib/AssImp/include/material.h"

Material::Material(const std::string& name, aiMaterial* data)
    :   m_name(name)
    ,   m_refCount(1)
    ,   m_diffuseTexture(NULL)
    ,   m_diffuseSampler(NULL)
    ,   m_hasDiffuseColour(false)
{
    for (unsigned int t = 0; t < data->GetTextureCount(aiTextureType_DIFFUSE); ++t)
    {
        aiString path;
        aiTextureMapping mapping = aiTextureMapping_UV;
        unsigned int texCoordIndex = 0;
        float blend = 1.0f;
        union { aiTextureOp op; UINT64 fudge; } textureOp; // these enums aren't properly padded to 64bit. without this, we corrupt the stack
        union { aiTextureMapMode mode; UINT64 fudge; } mapMode;
        textureOp.op = aiTextureOp_Multiply;
        mapMode.mode = aiTextureMapMode_Wrap;

        aiReturn result = data->GetTexture(aiTextureType_DIFFUSE, t, &path, &mapping, &texCoordIndex, &blend, /*&op, &mode*/&textureOp.op, &mapMode.mode);
        assert(result == aiReturn_SUCCESS);
        assert(mapping == aiTextureMapping_UV);
        //TEMP_REMOVE:assert(texCoordIndex == 0);

        m_diffuseTexture = TextureManager::Load(path.C_Str());

        TextureSamplerSetup::Addressing addressing = TextureSamplerSetup::num_Addressing;
        switch (mapMode.mode)
        {
        case aiTextureMapMode_Wrap:     addressing = TextureSamplerSetup::Addressing_Wrap;      break;
        case aiTextureMapMode_Clamp:    addressing = TextureSamplerSetup::Addressing_Clamp;     break;
        case aiTextureMapMode_Mirror:   addressing = TextureSamplerSetup::Addressing_Mirror;    break;
        default:                        assert(0);                                              break;
        }

        TextureSamplerSetup diffuseSamplerSetup;
        diffuseSamplerSetup.m_uAddressing = addressing;
        diffuseSamplerSetup.m_vAddressing = addressing;
        m_diffuseSampler = Device::Get()->CreateTextureSampler(diffuseSamplerSetup);
    }

    aiColor3D diffuseColour;
    if (data->Get(AI_MATKEY_COLOR_DIFFUSE, diffuseColour) == aiReturn_SUCCESS)
    {
        m_hasDiffuseColour = true;
        m_diffuseColour.x = diffuseColour.r;
        m_diffuseColour.y = diffuseColour.g;
        m_diffuseColour.z = diffuseColour.b;
        m_diffuseColour.w = 1.0f;
    }
}

Material::~Material()
{
    if (m_diffuseTexture)
        TextureManager::Free(m_diffuseTexture);

    if (m_diffuseSampler)
        delete m_diffuseSampler;
}

void Material::AddRef()
{
    ++m_refCount;
}

ULONG Material::Release()
{
    assert(m_refCount);
    return --m_refCount;
}
